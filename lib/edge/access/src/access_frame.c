#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/edge/access/src/access_internal.h"

static const char token_header[] = "Cf-Access-Jwt-Assertion";
static const char origin_header[] = "Origin";
static const char version_header[] = "MCP-Protocol-Version";
static const char method_header[] = "Mcp-Method";
static const char name_header[] = "Mcp-Name";
static const char head_end[] = "\r\n\r\n";

enum { HEAD_END_BYTES = sizeof head_end - 1 };

bool edge_memory_ok(const edge_frame *frame, const edge_out *out) {
    if (frame == NULL || frame->bytes == NULL || frame->capacity == 0 || frame->len > frame->capacity) {
        return false;
    }
    return out->capacity >= EDGE_MEMORY_BYTES;
}

void edge_work_open(edge_job *job) {
    core_arena_t arena;
    void *aligned = NULL;
    unsigned char *place = job->out->event + EDGE_TAIL_ROOM;
    if (core_arena_init(&arena, place, EDGE_ALIGN - 1u + EDGE_WORK_BYTES)) {
        aligned = core_arena_alloc(&arena, EDGE_WORK_BYTES, EDGE_ALIGN);
    }
    job->work.base = aligned;
    job->work.result = aligned;
    job->work.scratch = job->work.base + EDGE_SCRATCH_AT;
    job->work.claim = (char *)(job->work.base + EDGE_CLAIM_AT);
    job->work.used = 0;
}

void edge_work_wipe(edge_job *job) {
    if (job->work.base != NULL && job->work.used > 0) {
        memset(job->work.base, 0, job->work.used);
    }
    job->work.used = 0;
}

void edge_frame_wipe(edge_frame *frame) {
    if (frame == NULL || frame->bytes == NULL) {
        return;
    }
    memset(frame->bytes, 0, frame->len < frame->capacity ? frame->len : frame->capacity);
}

uint32_t edge_head_bytes(const unsigned char *bytes, uint32_t len) {
    size_t found = core_str_find((core_str_t){(const char *)bytes, len}, (core_str_t){head_end, HEAD_END_BYTES});
    return found == CORE_NPOS ? len : core_at_most_u32(found, len) + HEAD_END_BYTES;
}

static core_str_t header_of(const httpsrv_req_t *parsed, const char *name, size_t size) {
    return httpsrv_header(parsed, (core_str_t){name, size - 1u});
}

static core_str_t method_token(const unsigned char *bytes, const httpsrv_req_t *parsed) {
    size_t before_target = (size_t)(parsed->target.ptr - (const char *)bytes);
    return (core_str_t){(const char *)bytes, before_target - 1u};
}

static void summarize(edge_job *job, const httpsrv_req_t *parsed, uint32_t consumed) {
    edge_request *request = &job->request;
    const unsigned char *bytes = job->frame->bytes;
    request->path = parsed->path;
    request->token = header_of(parsed, token_header, sizeof token_header);
    request->origin = header_of(parsed, origin_header, sizeof origin_header);
    request->version = header_of(parsed, version_header, sizeof version_header);
    request->method = header_of(parsed, method_header, sizeof method_header);
    request->name = header_of(parsed, name_header, sizeof name_header);
    request->body = parsed->body;
    request->verb = httproute_verb_of(method_token(bytes, parsed));
    request->head_bytes = edge_head_bytes(bytes, consumed);
    request->body_bytes = consumed - request->head_bytes;
}

static void refuse_frame(edge_job *job, uint16_t status, uint32_t len) {
    edge_request *request = &job->request;
    request->framing = EDGE_UNFRAMED;
    request->status = status == 0 ? EDGE_STATUS_FAILED : status;
    request->head_bytes = edge_head_bytes(job->frame->bytes, len);
    request->body_bytes = len - request->head_bytes;
}

static void settle_framed(edge_job *job, uint32_t consumed) {
    const edge_request *request = &job->request;
    size_t values = request->version.len + request->method.len + request->name.len;
    if (values > EDGE_HEADERS_MAX) {
        refuse_frame(job, EDGE_STATUS_HEAD_TOO_LARGE, consumed);
        return;
    }
    job->request.framing = EDGE_FRAMED;
}

static void settle_unframed(edge_job *job, httpsrv_rc_t outcome) {
    const edge_frame *frame = job->frame;
    if (outcome != HTTPSRV_NEED_MORE) {
        refuse_frame(job, httpsrv_status_of(outcome), frame->len);
    } else if (frame->len >= frame->capacity) {
        refuse_frame(job, EDGE_STATUS_TOO_LARGE, frame->len);
    } else if (frame->peer_done) {
        refuse_frame(job, EDGE_STATUS_BAD_REQUEST, frame->len);
    } else {
        job->request.framing = EDGE_INCOMPLETE;
    }
}

static const char cookie_header[] = "Cookie";
static const char fetch_site_header[] = "Sec-Fetch-Site";

static bool same_header(core_str_t left, core_str_t right) {
    if (left.len != right.len) {
        return false;
    }
    for (size_t index = 0; index < left.len; index++) {
        if (core_ascii_lower(left.ptr[index]) != core_ascii_lower(right.ptr[index])) {
            return false;
        }
    }
    return true;
}

static sessioncheck_field field_of(const httpsrv_req_t *parsed, const char *name, size_t size) {
    core_str_t wanted = {name, size - 1u};
    sessioncheck_field field = {.value = httpsrv_header(parsed, wanted)};
    for (uint8_t index = 0; index < parsed->n_hdr; index++) {
        field.count += same_header(parsed->hdr[index].name, wanted) ? 1u : 0u;
    }
    return field;
}

static void summarize_door(edge_job *job, const httpsrv_req_t *parsed) {
    edge_request *request = &job->request;
    if (job->config->door == NULL) {
        return;
    }
    request->cookie = field_of(parsed, cookie_header, sizeof cookie_header);
    request->own_page = field_of(parsed, origin_header, sizeof origin_header);
    request->fetch_site = field_of(parsed, fetch_site_header, sizeof fetch_site_header);
}

static httpsrv_req_t *work_request(edge_job *job) {
    core_arena_t arena;
    if (!core_arena_init(&arena, job->work.base, EDGE_WORK_BYTES)) {
        return NULL;
    }
    return core_arena_alloc(&arena, sizeof(httpsrv_req_t), EDGE_ALIGN);
}

void edge_frame_request(edge_job *job) {
    httpsrv_req_t *parsed = work_request(job);
    edge_frame *frame = job->frame;
    size_t consumed = 0;
    uint32_t used = 0;
    httpsrv_rc_t outcome;
    httpsrv_input_t input = {(char *)frame->bytes, frame->len, EDGE_BODY_MAX};
    if (parsed == NULL) return;
    job->work.used = sizeof *parsed;
    outcome = httpsrv_parse(&input, parsed, &consumed);
    if (outcome != HTTPSRV_DONE || consumed > frame->len || !core_narrow_u32(consumed, &used)) {
        settle_unframed(job, outcome == HTTPSRV_DONE ? HTTPSRV_BAD_REQUEST : outcome);
        return;
    }
    summarize(job, parsed, used);
    summarize_door(job, parsed);
    settle_framed(job, used);
}

static edge_rc edge_settle(edge_job *job) {
    if (job->request.framing == EDGE_INCOMPLETE) {
        edge_work_wipe(job);
        return EDGE_NEED_MORE;
    }
    if (job->request.framing == EDGE_UNFRAMED) {
        job->decision.reason = HTTP_REFUSED_FRAME;
        job->decision.status = job->request.status;
        return edge_write_refused(job);
    }
    edge_decide(job);
    return job->decision.reason == 0 ? edge_write_received(job) : edge_write_refused(job);
}

edge_rc edge_access_frame(const edge_access_config *config, edge_frame *frame, uint64_t conn, edge_out *out) {
    edge_job job = {.config = config, .frame = frame, .out = out, .conn = conn};
    if (out == NULL || out->event == NULL) {
        edge_frame_wipe(frame);
        return EDGE_REFUSED;
    }
    out->len = 0;
    if (!edge_access_ready(config) || !edge_memory_ok(frame, out)) {
        return edge_write_failed(&job);
    }
    edge_work_open(&job);
    edge_frame_request(&job);
    return edge_settle(&job);
}
