#include <string.h>

#include "lib/fmt/httpdef/httpdef.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/desk/work/content_bind/src/cbind_internal.h"

enum { CBIND_BUDGET_DEFAULT_MS = 5000 };

static clockwake_need cbind_need_of(const content_bind_state *state) {
    if (state->config.configured == 0u || state->has_job == 0u || state->call_in_flight != 0u) {
        return (clockwake_need){.seconds = 0u, .data_time = false};
    }
    if (state->phase != CBIND_PHASE_FETCHING || state->console_locked != 0u || state->monitor_down != 0u) {
        return (clockwake_need){.seconds = 0u, .data_time = false};
    }
    return (clockwake_need){.seconds = 1u, .data_time = true};
}

static uint32_t cbind_next_call_id(const content_bind_state *state) {
    return state->next_call == 0u ? 1u : state->next_call;
}

static uint16_t cbind_budget_ms(const cbind_config *cfg) {
    return (cfg->budget_ms > 0u && cfg->budget_ms <= OUTCALL_BUDGET_MAX_MS) ? cfg->budget_ms : CBIND_BUDGET_DEFAULT_MS;
}

typedef struct cbind_fail_spec {
    uint8_t fail_code;
    uint8_t blob_slot;
    uint16_t pad;
    uint32_t untypeable_count;
} cbind_fail_spec;

static void cbind_emit_fail(const cbind_job *job, const cbind_fail_spec *spec, ev_out *out) {
    work_club_fail_detail detail = {0};
    work_content_failed failed = {0};
    memcpy(detail.job_id, job->job_id, WORK_CONTENT_ID_BYTES);
    detail.lease_seq = job->lease_seq;
    detail.untypeable_count = spec->untypeable_count;
    detail.fail_code = spec->fail_code;
    detail.blob_slot = spec->blob_slot;
    content_bind_emit_fail_detail(out, &detail);
    memcpy(failed.job_id, job->job_id, WORK_CONTENT_ID_BYTES);
    memcpy(failed.pub_id, job->pub_id, WORK_CONTENT_ID_BYTES);
    failed.lease_seq = job->lease_seq;
    failed.fail_code = spec->fail_code;
    failed.blob_slot = spec->blob_slot;
    content_bind_emit_content_failed(out, &failed);
}

static void cbind_emit_run_start(const cbind_job *job, ev_out *out) {
    work_run_wanted wanted = {.site_id = job->site_id, .flags = job->flags};
    memcpy(wanted.job_id, job->job_id, WORK_CONTENT_ID_BYTES);
    memcpy(wanted.pub_id, job->pub_id, WORK_CONTENT_ID_BYTES);
    memcpy(wanted.playbook_hash, job->playbook_hash, WORK_CONTENT_HASH_BYTES);
    memcpy(wanted.content_hash, job->content_hash, WORK_CONTENT_HASH_BYTES);
    content_bind_emit_run_wanted(out, &wanted);
}

static void cbind_emit_stage(const cbind_job *job, ev_out *out) {
    work_media_stage_wanted stage = {.lease_seq = job->lease_seq, .image_count = job->image_count};
    uint32_t tail_bytes = (uint32_t)job->image_count * WORK_CLUB_IMAGE_REF_BYTES;
    unsigned char *tail;
    memcpy(stage.job_id, job->job_id, WORK_CONTENT_ID_BYTES);
    memcpy(stage.pub_id, job->pub_id, WORK_CONTENT_ID_BYTES);
    tail = content_bind_emit_media_stage(out, &stage, tail_bytes);
    if (tail == NULL) return;
    for (uint8_t idx = 0u; idx < job->image_count; idx++) {
        memcpy(tail + (size_t)idx * WORK_CLUB_IMAGE_REF_BYTES, &job->images[idx], WORK_CLUB_IMAGE_REF_BYTES);
    }
    ev_commit(out);
}

static void cbind_emit_bound(const cbind_job *job, const cbind_text_parsed *parsed, ev_out *out) {
    uint16_t field_count = parsed == NULL ? 0u : parsed->field_count;
    uint32_t tail_bytes = (uint32_t)field_count * WORK_CONTENT_FIELD_BYTES;
    work_content_bound bound = {.field_count = field_count, .has_text_blob = job->has_text_blob,
                                .image_count = job->image_count};
    unsigned char *tail;
    memcpy(bound.job_id, job->job_id, WORK_CONTENT_ID_BYTES);
    memcpy(bound.pub_id, job->pub_id, WORK_CONTENT_ID_BYTES);
    memcpy(bound.content_hash, job->content_hash, WORK_CONTENT_HASH_BYTES);
    memcpy(bound.text_blob_hash, job->text_blob_hash, WORK_CONTENT_HASH_BYTES);
    cbind_fill_image_hashes(job, bound.image_hashes);
    tail = content_bind_emit_content_bound(out, &bound, tail_bytes);
    if (tail == NULL) return;
    for (uint16_t idx = 0u; idx < field_count; idx++) {
        memcpy(tail + (size_t)idx * WORK_CONTENT_FIELD_BYTES, &parsed->fields[idx], WORK_CONTENT_FIELD_BYTES);
    }
    ev_commit(out);
}

void content_bind_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const content_bind_state *state = content_bind_read_state(view);
    clockwake_need need;
    (void)head;
    if (state == NULL) return;
    need = cbind_need_of(state);
    if (need.seconds != 0u) {
        outcall_want want = {.call = cbind_next_call_id(state), .service = CBIND_SERVICE, .operation = CBIND_OP_BLOB,
                             .budget_ms = cbind_budget_ms(&state->config), .attempts_max = 1u};
        content_bind_emit_want(out, &want);
        need = (clockwake_need){.seconds = 0u, .data_time = false};
    }
    clockwake_after_tick(out, CBIND_SLOT_CLOCK_WAKE, need, event);
}

void content_bind_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    (void)view;
    (void)head;
    (void)event;
    clockwake_after_start(out, CBIND_SLOT_CLOCK_WAKE, (clockwake_need){.seconds = 0u, .data_time = false});
}

static void cbind_fail_job_event(const work_club_job_content *event, uint8_t fail_code, uint8_t bad_slot, ev_out *out) {
    cbind_job temp = {.lease_seq = event->lease_seq};
    cbind_fail_spec spec = {.fail_code = fail_code, .blob_slot = bad_slot};
    memcpy(temp.job_id, event->job_id, WORK_CONTENT_ID_BYTES);
    memcpy(temp.pub_id, event->pub_id, WORK_CONTENT_ID_BYTES);
    cbind_emit_fail(&temp, &spec, out);
}

void content_bind_on_job_content(const ev_view *view, const ev_head *head, const work_club_job_content *event, ev_out *out) {
    const content_bind_state *state = content_bind_read_state(view);
    ev_bytes tail = {0};
    work_club_image_ref images[WORK_CONTENT_IMAGES_MAX];
    uint8_t bad_slot = 0u;
    uint8_t fail_code;
    (void)head;
    if (state == NULL || event->committed == 0u || state->has_job != 0u) return;
    tail.bytes = ev_view_tail(view, &tail.len);
    if (!cbind_job_content_ok(event, tail)) return;
    memset(images, 0, sizeof images);
    for (uint8_t idx = 0u; idx < event->image_count; idx++) {
        memcpy(&images[idx], tail.bytes + (size_t)idx * WORK_CLUB_IMAGE_REF_BYTES, WORK_CLUB_IMAGE_REF_BYTES);
    }
    fail_code = cbind_job_precheck(event, images, &bad_slot);
    if (fail_code != WORK_FAIL_NONE) { cbind_fail_job_event(event, fail_code, bad_slot, out); return; }
    clockwake_after_step(out, CBIND_SLOT_CLOCK_WAKE, (clockwake_need){.seconds = 1u, .data_time = true},
                               state->wake_seconds);
}

static void cbind_emit_go_req(const cbind_req_ctx *ctx, ev_out *out) {
    cbind_req_out built = {.tail = ctx->scratch + CBIND_REQ_ARENA_BYTES, .tail_cap = CBIND_REQ_TAIL_MAX};
    uint32_t outcome = cbind_build_blob_req(ctx, &built);
    unsigned char *dst;
    if (outcome != OUTCALL_OUTCOME_OK) {
        outcall_result refused = {.go_seq = ctx->head->seq, .outcome = cbind_u8_of(outcome), .exchanged = 0u};
        content_bind_emit_result(out, &refused);
        return;
    }
    dst = content_bind_emit_request(out, &built.fixed, built.tail_bytes);
    if (dst == NULL) return;
    if (built.tail_bytes > 0u) memcpy(dst, built.tail, built.tail_bytes);
    ev_commit(out);
}

void content_bind_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out) {
    const content_bind_state *state = content_bind_read_state(view);
    uint32_t room_bytes = 0u;
    unsigned char *room = ev_scratch(out, &room_bytes);
    cbind_req_ctx ctx;
    if (state == NULL || event->service != CBIND_SERVICE || event->operation != CBIND_OP_BLOB || room == NULL) return;
    if (room_bytes < (uint32_t)CBIND_REQ_ARENA_BYTES + CBIND_REQ_TAIL_MAX) return;
    ctx = (cbind_req_ctx){.state = state, .head = head, .event = event, .scratch = room};
    cbind_emit_go_req(&ctx, out);
}

typedef struct cbind_answer_spec {
    uint8_t verdict;
    uint8_t fail_code;
    uint16_t pad;
    uint32_t untypeable;
} cbind_answer_spec;

typedef struct cbind_reply_ctx {
    const ev_view *view;
    const content_bind_state *state;
    const outcall_answered_headers *event;
    ev_out *out;
    void *room;
    core_str_t body;
} cbind_reply_ctx;

static void cbind_finish_answer(const cbind_reply_ctx *ctx, const cbind_answer_spec *spec) {
    const content_bind_state *state = ctx->state;
    const outcall_answered_headers *event = ctx->event;
    cbind_done_arg arg = {.lease_seq = state->job.lease_seq, .untypeable_count = spec->untypeable,
                          .verdict = spec->verdict, .fail_code = spec->fail_code, .blob_slot = state->fetch_slot};
    outcall_result result = {.go_seq = event->go_seq, .http_status = event->status <= OUTCALL_STATUS_MAX ? event->status : 0u,
                             .retry_after_s = event->retry_after_s <= OUTCALL_RETRY_AFTER_MAX ? event->retry_after_s : 0u,
                             .outcome = spec->verdict == CBIND_VERDICT_OK ? OUTCALL_OUTCOME_OK : OUTCALL_OUTCOME_BAD_ANSWER,
                             .exchanged = event->exchanged != 0u ? 1u : 0u};
    memcpy(arg.job_id, state->job.job_id, WORK_CONTENT_ID_BYTES);
    memcpy(result.done_arg, &arg, sizeof arg);
    content_bind_emit_result(ctx->out, &result);
}

static void cbind_answer_emit(const cbind_reply_ctx *ctx, uint8_t verdict, uint8_t fail_code, uint32_t untypeable) {
    cbind_answer_spec spec = {.verdict = verdict, .fail_code = fail_code, .untypeable = untypeable};
    cbind_finish_answer(ctx, &spec);
}

static void cbind_handle_text_blob(const cbind_reply_ctx *ctx) {
    cbind_text_parsed *parsed = ctx->room;
    unsigned char *room = ctx->room;
    cbind_answer_spec spec = {0};
    if (!cbind_parse_text_blob(ctx->body, room + CBIND_PARSE_SCRATCH_OFFSET, CBIND_JPULL_SCRATCH, parsed)) {
        cbind_answer_emit(ctx, CBIND_VERDICT_FAIL, WORK_FAIL_BAD_CONTENT, 0u);
        return;
    }
    if (parsed->untypeable_count > 0u) {
        cbind_answer_emit(ctx, CBIND_VERDICT_FAIL, WORK_FAIL_TEXT_NOT_TYPEABLE, parsed->untypeable_count);
        return;
    }
    cbind_emit_bound(&ctx->state->job, parsed, ctx->out);
    spec.verdict = CBIND_VERDICT_OK;
    cbind_finish_answer(ctx, &spec);
}

static uint8_t cbind_answer_body(const ev_view *view, const outcall_answered_headers *event, core_str_t *out_body) {
    uint32_t blob_len = 0u;
    uint32_t tail_bytes = 0u;
    const unsigned char *blob_ptr;
    const unsigned char *tail;
    if (event->in_blob != 0u) {
        blob_ptr = ev_view_blob(view, event->blob_hash, &blob_len);
        if (blob_ptr == NULL) return WORK_FAIL_BLOB_MISSING;
        *out_body = (core_str_t){(const char *)blob_ptr, blob_len};
        return WORK_FAIL_NONE;
    }
    tail = ev_view_tail(view, &tail_bytes);
    if (event->body_bytes > tail_bytes || (tail == NULL && event->body_bytes > 0u)) return WORK_FAIL_BLOB_FETCH;
    *out_body = (core_str_t){(const char *)tail, event->body_bytes};
    return WORK_FAIL_NONE;
}

static uint8_t cbind_answer_outcome_fail(const outcall_answered_headers *event) {
    if (event->outcome != OUTCALL_OUTCOME_OK) {
        return event->outcome == OUTCALL_OUTCOME_TOO_LARGE ? WORK_FAIL_BLOB_TOO_LARGE : WORK_FAIL_BLOB_FETCH;
    }
    if (event->status != HTTP_STATUS_OK) return event->status == HTTP_STATUS_CONTENT_TOO_LARGE ? WORK_FAIL_BLOB_TOO_LARGE : WORK_FAIL_BLOB_FETCH;
    return WORK_FAIL_NONE;
}

static uint8_t cbind_verify_decoded_text(core_str_t text, const uint8_t expected_hash[WORK_CONTENT_HASH_BYTES], uint32_t expected_len) {
    uint8_t computed[WORK_CONTENT_HASH_BYTES];
    if (text.len != expected_len) return WORK_FAIL_BLOB_LEN_MISMATCH;
    if (!sha256_of(text.ptr == NULL ? "" : text.ptr, text.len, computed)) return WORK_FAIL_BLOB_HASH_MISMATCH;
    return memcmp(computed, expected_hash, sizeof computed) == 0 ? WORK_FAIL_NONE : WORK_FAIL_BLOB_HASH_MISMATCH;
}

static uint8_t cbind_parse_answer(const cbind_reply_ctx *ctx, cbind_reply_parsed *reply) {
    bool text_slot = ctx->state->fetch_slot == 0u;
    size_t body_max = text_slot ? (size_t)CBIND_REPLY_BODY_MAX : (size_t)CBIND_REPLY_IMAGE_BODY_MAX;
    size_t work_bytes = text_slot ? (size_t)CBIND_REPLY_WORK_BYTES : (size_t)CBIND_REPLY_IMAGE_WORK_BYTES;
    unsigned char *work = (unsigned char *)ctx->room + CBIND_TEXT_ROOM_OFFSET;
    if (ctx->body.len > body_max) return WORK_FAIL_BLOB_TOO_LARGE;
    if (!cbind_parse_reply(ctx->body, work, work_bytes, reply)) return WORK_FAIL_BLOB_FETCH;
    return WORK_FAIL_NONE;
}

static uint8_t cbind_verify_answer_envelope_hash(const cbind_reply_ctx *ctx) {
    uint8_t computed[WORK_CONTENT_HASH_BYTES];
    if (ctx->event->in_blob == 0u) return WORK_FAIL_NONE;
    if (!sha256_of(ctx->body.ptr == NULL ? "" : ctx->body.ptr, ctx->body.len, computed)) {
        return WORK_FAIL_BLOB_HASH_MISMATCH;
    }
    return memcmp(computed, ctx->event->blob_hash, sizeof computed) == 0 ? WORK_FAIL_NONE : WORK_FAIL_BLOB_HASH_MISMATCH;
}

static uint8_t cbind_verify_answer_head(cbind_reply_ctx *ctx, uint8_t expected_hash[WORK_CONTENT_HASH_BYTES], uint32_t *expected_len) {
    uint8_t err_code = cbind_answer_outcome_fail(ctx->event);
    if (err_code != WORK_FAIL_NONE) return err_code;
    if (!cbind_expected_blob(ctx->state, ctx->state->fetch_slot, expected_hash, expected_len)) return WORK_FAIL_BLOB_FETCH;
    err_code = cbind_answer_body(ctx->view, ctx->event, &ctx->body);
    if (err_code != WORK_FAIL_NONE) return err_code;
    return cbind_verify_answer_envelope_hash(ctx);
}

static uint8_t cbind_verify_blob_reply(cbind_reply_ctx *ctx) {
    uint8_t expected_hash[WORK_CONTENT_HASH_BYTES];
    uint32_t expected_len = 0u;
    cbind_reply_parsed reply;
    uint8_t err_code = cbind_verify_answer_head(ctx, expected_hash, &expected_len);
    if (err_code != WORK_FAIL_NONE) return err_code;
    err_code = cbind_parse_answer(ctx, &reply);
    if (err_code != WORK_FAIL_NONE) return err_code;
    if (reply.is_error != 0u) return cbind_refusal_fail_code(reply.text);
    err_code = cbind_verify_decoded_text(reply.text, expected_hash, expected_len);
    if (err_code != WORK_FAIL_NONE) return err_code;
    ctx->body = reply.text;
    return WORK_FAIL_NONE;
}

static bool cbind_answer_room(cbind_reply_ctx *ctx) {
    uint32_t room_bytes = 0u;
    unsigned char *room = ev_scratch(ctx->out, &room_bytes);
    if (room == NULL || room_bytes < (uint32_t)CBIND_SCRATCH_BYTES) return false;
    ctx->room = room;
    return true;
}

static void cbind_answer_text_or_img(const cbind_reply_ctx *ctx) {
    const content_bind_state *state = ctx->state;
    if (state->fetch_slot == 0u) {
        cbind_handle_text_blob(ctx);
        return;
    }
    if (state->job.has_text_blob == 0u && state->fetch_slot == state->job.image_count) {
        cbind_emit_bound(&state->job, NULL, ctx->out);
    }
    cbind_answer_emit(ctx, CBIND_VERDICT_OK, WORK_FAIL_NONE, 0u);
}

void content_bind_on_answered(const ev_view *view, const ev_head *head, const outcall_answered_headers *event, ev_out *out) {
    const content_bind_state *state = content_bind_read_state(view);
    cbind_reply_ctx ctx = {.view = view, .state = state, .event = event, .out = out};
    uint8_t err_code;
    (void)head;
    if (state == NULL || state->call_in_flight == 0u || event->go_seq != state->active_go_seq) return;
    if (!cbind_answer_room(&ctx)) {
        cbind_answer_emit(&ctx, CBIND_VERDICT_FAIL, WORK_FAIL_BLOB_FETCH, 0u);
        return;
    }
    err_code = cbind_verify_blob_reply(&ctx);
    if (err_code != WORK_FAIL_NONE) {
        cbind_answer_emit(&ctx, CBIND_VERDICT_FAIL, err_code, 0u);
        return;
    }
    cbind_answer_text_or_img(&ctx);
}

static void cbind_done_fail(const content_bind_state *state, const cbind_done_arg *arg, ev_out *out) {
    cbind_fail_spec spec = {
        .fail_code = (arg->fail_code >= 1u && arg->fail_code <= WORK_FAIL_MAX) ? arg->fail_code : WORK_FAIL_BLOB_FETCH,
        .blob_slot = arg->blob_slot <= WORK_CONTENT_IMAGES_MAX ? arg->blob_slot : 0u,
        .untypeable_count = arg->untypeable_count};
    cbind_emit_fail(&state->job, &spec, out);
    clockwake_after_step(out, CBIND_SLOT_CLOCK_WAKE, (clockwake_need){.seconds = 0u, .data_time = false},
                               state->wake_seconds);
}

static bool cbind_done_matches(const content_bind_state *state, const outcall_done *event) {
    if (state == NULL || state->has_job == 0u || state->call_in_flight == 0u) return false;
    return event->service == CBIND_SERVICE && event->operation == CBIND_OP_BLOB && event->call == state->active_call;
}

void content_bind_on_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out) {
    const content_bind_state *state = content_bind_read_state(view);
    cbind_done_arg arg;
    clockwake_need next_need = {.seconds = 0u, .data_time = false};
    (void)head;
    if (!cbind_done_matches(state, event)) return;
    memcpy(&arg, event->done_arg, sizeof arg);
    if (event->outcome != OUTCALL_OUTCOME_OK || arg.verdict != CBIND_VERDICT_OK) {
        cbind_done_fail(state, &arg, out);
        return;
    }
    if (state->fetch_slot < state->job.image_count) next_need = (clockwake_need){.seconds = 1u, .data_time = true};
    else if (state->job.image_count > 0u) cbind_emit_stage(&state->job, out);
    else cbind_emit_run_start(&state->job, out);
    clockwake_after_step(out, CBIND_SLOT_CLOCK_WAKE, next_need, state->wake_seconds);
}

void content_bind_on_media_staged(const ev_view *view, const ev_head *head, const work_media_staged *event, ev_out *out) {
    const content_bind_state *state = content_bind_read_state(view);
    (void)head;
    if (state == NULL || state->phase != CBIND_PHASE_STAGING || state->has_job == 0u) return;
    if (event->lease_seq != state->job.lease_seq || memcmp(event->job_id, state->job.job_id, WORK_CONTENT_ID_BYTES) != 0) {
        return;
    }
    if (event->succeeded != 0u && event->image_count == state->job.image_count) {
        cbind_emit_run_start(&state->job, out);
        return;
    }
    cbind_fail_spec spec = {.fail_code = WORK_FAIL_MEDIA_STAGE};
    cbind_emit_fail(&state->job, &spec, out);
}

static void cbind_on_wake_event(const ev_view *view, const ev_head *head, ev_out *out) {
    const content_bind_state *state = content_bind_read_state(view);
    content_bind_state next;
    (void)head;
    if (state == NULL) return;
    next = *state;
    next.console_locked = 0u;
    next.monitor_down = 0u;
    clockwake_after_step(out, CBIND_SLOT_CLOCK_WAKE, cbind_need_of(&next), state->wake_seconds);
}

void content_bind_on_unlocked(const ev_view *view, const ev_head *head,
                              const guest_console_unlocked *event, ev_out *out) {
    (void)event;
    cbind_on_wake_event(view, head, out);
}

void content_bind_on_monitor_up(const ev_view *view, const ev_head *head,
                                const guest_monitor_up *event, ev_out *out) {
    (void)event;
    cbind_on_wake_event(view, head, out);
}
