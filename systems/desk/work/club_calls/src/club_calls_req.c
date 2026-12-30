#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/hex.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/jw/jw.h"
#include "systems/desk/work/club_calls/src/club_calls_internal.h"

typedef struct club_calls_req_work {
    unsigned char *json_room;
    unsigned char *path_room;
    unsigned char *auth_room;
    unsigned char *body_room;
    uint32_t json_bytes, path_bytes, auth_bytes, body_bytes;
} club_calls_req_work;

enum { HEADER_VERSION = 0, HEADER_METHOD = 1, HEADER_TOOL = 2, CLUB_HEADER_COUNT = 3, CLUB_HEADER_EXTRA_BYTES = 65 };
enum { REQUEST_METHOD_BYTES = sizeof "POST" - 1, REQUEST_TYPE_BYTES = sizeof "application/json" - 1 };

static const core_str_t club_calls_header_names[CLUB_HEADER_COUNT] = {
    {.ptr = "MCP-Protocol-Version", .len = sizeof "MCP-Protocol-Version" - 1u},
    {.ptr = "Mcp-Method", .len = sizeof "Mcp-Method" - 1u},
    {.ptr = "Mcp-Name", .len = sizeof "Mcp-Name" - 1u}
};

static const core_str_t club_calls_header_values[CLUB_HEADER_COUNT] = {
    {.ptr = "2026-07-28", .len = sizeof "2026-07-28" - 1u},
    {.ptr = "tools/call", .len = sizeof "tools/call" - 1u},
    {.ptr = "posting", .len = sizeof "posting" - 1u}
};

static void club_calls_put_kv(json_writer_t *writer, const char *key, core_str_t value) {
    json_w_key(writer, core_str_from_cstr(key)); json_w_string(writer, value);
}

static void club_calls_put_hex(json_writer_t *writer, const char *key, const uint8_t *bytes, size_t count) {
    char hex[WORK_CLUB_HASH_BYTES * CORE_HEX_SIGNS_OF_BYTE];
    if (count > WORK_CLUB_HASH_BYTES) return;
    core_hex_write(hex, bytes, count);
    club_calls_put_kv(writer, key, (core_str_t){hex, count * CORE_HEX_SIGNS_OF_BYTE});
}

static void club_calls_write_evidence(json_writer_t *writer, const club_calls_pending_report *report) {
    uint8_t count = report->head.evidence_count > WORK_CLUB_EVIDENCE_MAX ? WORK_CLUB_EVIDENCE_MAX : report->head.evidence_count;
    json_w_key(writer, core_str_from_cstr("evidence_hashes"));
    json_w_begin_array(writer);
    for (uint8_t index = 0u; index < count; index++) {
        char hex[WORK_CLUB_HASH_BYTES * CORE_HEX_SIGNS_OF_BYTE]; core_hex_write(hex, report->evidence[index], WORK_CLUB_HASH_BYTES);
        json_w_string(writer, (core_str_t){hex, sizeof hex});
    }
    json_w_end_array(writer);
}

static const char *club_calls_fail_reason(uint8_t code) {
    static const char *const names[10] = {"", "blob missing", "blob hash mismatch", "blob length mismatch",
        "blob too large", "blob fetch failed", "text not typeable", "bad content", "media stage failed", "lease lost"};
    return code <= WORK_FAIL_MAX ? names[code] : "bad content";
}

static void club_calls_write_fail_reason(json_writer_t *writer, const club_calls_state *state, bool has_fd) {
    const club_calls_pending_report *report = &state->report;
    const char *reason = has_fd ? club_calls_fail_reason(state->fail_detail.fail_code) : club_calls_report_reason_text(&report->head);
    if (reason[0] != '\0') club_calls_put_kv(writer, "reason", core_str_from_cstr(reason));
    if (has_fd && state->fail_detail.fail_code == WORK_FAIL_TEXT_NOT_TYPEABLE) {
        json_w_key(writer, core_str_from_cstr("untypeable_count"));
        json_w_u64(writer, state->fail_detail.untypeable_count);
    }
}

static void club_calls_write_report_args(json_writer_t *writer, const club_calls_state *state) {
    const club_calls_pending_report *report = &state->report;
    bool has_fd = state->has_fail_detail != 0u && state->fail_detail.lease_seq == report->head.lease_seq &&
                  memcmp(state->fail_detail.job_id, report->head.job_id, WORK_CLUB_ID_BYTES) == 0;
    club_calls_put_kv(writer, "action", core_str_from_cstr("desk_report"));
    club_calls_put_hex(writer, "job_id", report->head.job_id, WORK_CLUB_ID_BYTES);
    club_calls_put_hex(writer, "pub_id", report->head.pub_id, WORK_CLUB_ID_BYTES);
    json_w_key(writer, core_str_from_cstr("lease_seq")); json_w_u64(writer, report->head.lease_seq);
    club_calls_put_kv(writer, "result", core_str_from_cstr(club_calls_result_name(report->head.result)));
    club_calls_write_fail_reason(writer, state, has_fd);
    json_w_key(writer, core_str_from_cstr("stop_reason"));
    json_w_u64(writer, report->head.result == WORK_CLUB_RES_FAILED ? WORK_CLUB_STOP_NONE : report->head.stop_reason);
    json_w_key(writer, core_str_from_cstr("submitted")); json_w_bool(writer, report->head.submitted != 0u);
    if (report->head.result == WORK_CLUB_RES_LIVE && report->head.url_bytes > 0u && report->head.url_bytes <= WORK_CLUB_URL_MAX)
        club_calls_put_kv(writer, "url", (core_str_t){report->url, report->head.url_bytes});
    club_calls_write_evidence(writer, report);
}

static void club_calls_write_args(json_writer_t *writer, const club_calls_state *state, uint16_t operation) {
    json_w_key(writer, core_str_from_cstr("arguments"));
    json_w_begin_object(writer);
    if (operation == CLUB_OP_CLAIM) club_calls_put_kv(writer, "action", core_str_from_cstr("desk_claim"));
    else if (operation == CLUB_OP_REPORT) club_calls_write_report_args(writer, state);
    else {
        club_calls_put_kv(writer, "action", core_str_from_cstr("desk_renew"));
        club_calls_put_hex(writer, "job_id", state->active_job.job_id, WORK_CLUB_ID_BYTES);
        json_w_key(writer, core_str_from_cstr("lease_seq")); json_w_u64(writer, state->active_job.lease_seq);
    }
    json_w_end_object(writer);
}

static void club_calls_write_meta(json_writer_t *writer) {
    json_w_key(writer, core_str_from_cstr("_meta"));
    json_w_begin_object(writer);
    club_calls_put_kv(writer, "io.modelcontextprotocol/protocolVersion", core_str_from_cstr("2026-07-28"));
    json_w_key(writer, core_str_from_cstr("io.modelcontextprotocol/clientCapabilities"));
    json_w_begin_object(writer);
    json_w_end_object(writer);
    json_w_end_object(writer);
}

static bool club_calls_write_json(const club_calls_req_in *input, club_calls_req_work *work) {
    core_buf_t buf; json_writer_t writer;
    if (!core_buf_init(&buf, (char *)work->json_room, CLUB_REQ_JSON_MAX) || !json_w_init(&writer, &buf)) return false;
    json_w_begin_object(&writer);
    club_calls_put_kv(&writer, "jsonrpc", core_str_from_cstr("2.0"));
    json_w_key(&writer, core_str_from_cstr("id")); json_w_u64(&writer, input->event->call == 0u ? 1u : input->event->call);
    club_calls_put_kv(&writer, "method", core_str_from_cstr("tools/call"));
    json_w_key(&writer, core_str_from_cstr("params"));
    json_w_begin_object(&writer);
    club_calls_put_kv(&writer, "name", core_str_from_cstr("posting"));
    club_calls_write_args(&writer, input->state, input->event->operation);
    club_calls_write_meta(&writer);
    json_w_end_object(&writer);
    json_w_end_object(&writer);
    if (!json_w_done(&writer) || core_buf_len(&buf) > CLUB_REQ_JSON_MAX) return false;
    work->json_bytes = club_calls_u32_of(core_buf_len(&buf));
    return true;
}

static bool club_calls_wrap_literal(unsigned char *room, size_t cap, core_str_t lit, uint32_t *out_bytes) {
    core_buf_t buf; cred_writer writer = {0};
    if (!core_buf_init(&buf, (char *)room, cap)) return false;
    writer.out = &buf; cred_put_literal(&writer, lit);
    if (core_buf_overflow(&buf) || writer.depth != 0u || core_buf_len(&buf) > cap) return false;
    *out_bytes = club_calls_u32_of(core_buf_len(&buf)); return true;
}

static bool club_calls_build_auth_tmpl(const club_calls_config *config, club_calls_req_work *work) {
    core_buf_t buf; cred_writer writer = {0};
    core_str_t name = {config->secret_name, config->secret_name_bytes};
    if (name.len == 0u) name = core_str_from_cstr("DESK_CLUB_TOKEN");
    if (!club_calls_secret_name_valid(name) || !core_buf_init(&buf, (char *)work->auth_room, CLUB_REQ_AUTH_MAX)) return false;
    writer.out = &buf; cred_open(&writer, CRED_GROUP, 0u);
    cred_put_literal(&writer, core_str_from_cstr("Bearer ")); cred_put_name(&writer, CRED_SECRET, name);
    cred_close(&writer);
    if (core_buf_overflow(&buf) || writer.depth != 0u || core_buf_len(&buf) > CLUB_REQ_AUTH_MAX) return false;
    work->auth_bytes = club_calls_u32_of(core_buf_len(&buf)); return true;
}

static unsigned char *club_calls_append(unsigned char *dst, const void *src, size_t len) {
    if (len > 0u) memcpy(dst, src, len);
    return dst + len;
}

static void club_calls_copy_req_tail(const club_calls_config *config, const club_calls_req_work *work,
                                     unsigned char *tail) {
    unsigned char *cursor = club_calls_append(tail, "POST", REQUEST_METHOD_BYTES);
    cursor = club_calls_append(cursor, config->host, config->host_bytes);
    cursor = club_calls_append(cursor, work->path_room, work->path_bytes);
    cursor = club_calls_append(cursor, "application/json", REQUEST_TYPE_BYTES);
    cursor = club_calls_append(cursor, work->auth_room, work->auth_bytes);
    cursor = club_calls_append(cursor, work->body_room, work->body_bytes);
    for (size_t index = 0u; index < CLUB_HEADER_COUNT; index++)
        cursor = club_calls_append(cursor, club_calls_header_names[index].ptr, club_calls_header_names[index].len);
    for (size_t index = 0u; index < CLUB_HEADER_COUNT; index++)
        cursor = club_calls_append(cursor, club_calls_header_values[index].ptr, club_calls_header_values[index].len);
}

static void club_calls_init_headers(outcall_request_headers *fixed) {
    fixed->header_count = CLUB_HEADER_COUNT;
    fixed->header_name_bytes_1 = club_calls_u8_of(club_calls_header_names[HEADER_VERSION].len);
    fixed->header_name_bytes_2 = club_calls_u8_of(club_calls_header_names[HEADER_METHOD].len);
    fixed->header_name_bytes_3 = club_calls_u8_of(club_calls_header_names[HEADER_TOOL].len);
    fixed->header_value_bytes_1 = club_calls_u8_of(club_calls_header_values[HEADER_VERSION].len);
    fixed->header_value_bytes_2 = club_calls_u8_of(club_calls_header_values[HEADER_METHOD].len);
    fixed->header_value_bytes_3 = club_calls_u8_of(club_calls_header_values[HEADER_TOOL].len);
}

static bool club_calls_pack_req(const club_calls_req_in *input, const club_calls_req_work *work, club_calls_req_out *built) {
    const club_calls_config *config = &input->state->config;
    size_t total = REQUEST_METHOD_BYTES + REQUEST_TYPE_BYTES + (size_t)config->host_bytes + work->path_bytes + work->auth_bytes + work->body_bytes +
                   CLUB_HEADER_EXTRA_BYTES;
    if (built->tail == NULL || total > built->tail_cap || total > CLUB_REQ_TAIL_MAX) return false;
    memset(&built->fixed, 0, sizeof built->fixed);
    built->fixed = (outcall_request_headers){
        .starts = input->event->starts, .go_seq = input->head->seq,
        .start_by_us = input->event->start_by_us, .deadline_us = input->event->deadline_us,
        .budget_ms = input->event->budget_ms <= OUTCALL_BUDGET_MAX_MS ? input->event->budget_ms : OUTCALL_BUDGET_MAX_MS,
        .answer_max = OUTCALL_ANSWER_MAX, .method_bytes = REQUEST_METHOD_BYTES, .host_bytes = config->host_bytes,
        .path_bytes = club_calls_u16_of(work->path_bytes), .type_bytes = REQUEST_TYPE_BYTES,
        .auth_bytes = club_calls_u16_of(work->auth_bytes), .body_bytes = work->body_bytes,
        .to_blob = input->event->operation == CLUB_OP_CLAIM ? 1u : 0u};
    club_calls_init_headers(&built->fixed);
    built->tail_bytes = club_calls_u32_of(total);
    club_calls_copy_req_tail(config, work, built->tail);
    return true;
}

static uint32_t club_calls_req_config_check(const club_calls_config *config) {
    if (config->configured == 0u) return OUTCALL_OUTCOME_NOT_CONFIGURED;
    if (config->host_bytes == 0u || config->host_bytes > WORK_CLUB_HOST_MAX) return OUTCALL_OUTCOME_NOT_CONFIGURED;
    return OUTCALL_OUTCOME_OK;
}

static uint32_t club_calls_req_precheck(const club_calls_req_in *input) {
    uint32_t config_check = club_calls_req_config_check(&input->state->config);
    if (config_check != OUTCALL_OUTCOME_OK) return config_check;
    if (input->event->service != CLUB_SERVICE || input->event->operation < CLUB_OP_CLAIM || input->event->operation > CLUB_OP_MAX) {
        return OUTCALL_OUTCOME_REFUSED;
    }
    if (input->event->operation == CLUB_OP_REPORT && input->state->has_report == 0u) return OUTCALL_OUTCOME_REFUSED;
    if (input->event->operation == CLUB_OP_RENEW && (input->state->has_active_job == 0u || input->state->active_job.lease_seq == 0u)) {
        return OUTCALL_OUTCOME_REFUSED;
    }
    return OUTCALL_OUTCOME_OK;
}

static uint32_t club_calls_build_parts(const club_calls_req_in *input, club_calls_req_work *work, club_calls_req_out *built) {
    core_str_t path = {input->state->config.path, input->state->config.path_bytes};
    if (path.len == 0u) path = core_str_from_cstr("/mcp");
    if (!club_calls_write_json(input, work)) return OUTCALL_OUTCOME_REFUSED;
    if (!club_calls_path_valid(path) || !club_calls_wrap_literal(work->path_room, CLUB_REQ_PATH_MAX, path, &work->path_bytes)) {
        return OUTCALL_OUTCOME_NOT_CONFIGURED;
    }
    if (!club_calls_build_auth_tmpl(&input->state->config, work)) return OUTCALL_OUTCOME_NOT_CONFIGURED;
    if (!club_calls_wrap_literal(work->body_room, CLUB_REQ_BODY_MAX, (core_str_t){(const char *)work->json_room, work->json_bytes}, &work->body_bytes)) {
        return OUTCALL_OUTCOME_REFUSED;
    }
    return club_calls_pack_req(input, work, built) ? OUTCALL_OUTCOME_OK : OUTCALL_OUTCOME_REFUSED;
}

uint32_t club_calls_build_request(const club_calls_req_in *input, unsigned char *scratch, size_t scratch_bytes,
                                  club_calls_req_out *built) {
    club_calls_req_work work = {0}; uint32_t check;
    if (built == NULL) return OUTCALL_OUTCOME_REFUSED;
    memset(&built->fixed, 0, sizeof built->fixed); built->tail_bytes = 0u;
    if (input == NULL || input->state == NULL || input->head == NULL || input->event == NULL ||
        scratch == NULL || scratch_bytes < CLUB_REQ_ARENA_BYTES) return OUTCALL_OUTCOME_REFUSED;
    check = club_calls_req_precheck(input);
    if (check != OUTCALL_OUTCOME_OK) return check;
    work.json_room = scratch; work.path_room = scratch + CLUB_REQ_JSON_MAX;
    work.auth_room = work.path_room + CLUB_REQ_PATH_MAX; work.body_room = work.auth_room + CLUB_REQ_AUTH_MAX;
    return club_calls_build_parts(input, &work, built);
}
