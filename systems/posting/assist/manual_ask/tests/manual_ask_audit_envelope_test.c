#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/view/rows/rows.h"
#include "manual_ask_audit_helpers.h"

typedef struct manual_ask_audit_env_out_state {
    uint32_t reserve_calls;
    uint32_t commit_calls;
    uint32_t event_count;
    uint32_t used;
    uint32_t pending_offset;
    uint32_t pending_len;
    uint32_t fail_reserve_at;
    uint32_t scratch_bytes;
    uint16_t pending_kind;
    bool pending;
    bool reserve_allowed;
    bool scratch_null;
    uint8_t reserved;
    uint16_t kinds[8];
    uint32_t lens[8];
    uint32_t offsets[8];
    unsigned char data[2048];
} manual_ask_audit_env_out_state;

static manual_ask_bench manual_ask_audit_env_bench;
static manual_ask_audit_env_out_state manual_ask_audit_env_out;
static ev_view_read manual_ask_audit_env_reads[4];
static manual_ask_scratch manual_ask_audit_env_scratch_area;
static unsigned char manual_ask_audit_env_request[sizeof(call_request)];
static char manual_ask_audit_env_reply_buffer[512];

static unsigned char *manual_ask_audit_env_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    uint32_t offset = manual_ask_audit_env_out.used;
    (void)out;
    manual_ask_audit_env_out.reserve_calls += 1u;
    if (!manual_ask_audit_env_out.reserve_allowed) return NULL;
    if (manual_ask_audit_env_out.fail_reserve_at != 0u &&
        manual_ask_audit_env_out.reserve_calls == manual_ask_audit_env_out.fail_reserve_at) return NULL;
    if (manual_ask_audit_env_out.event_count >= 8u) return NULL;
    if (offset > sizeof manual_ask_audit_env_out.data) return NULL;
    if (len > sizeof manual_ask_audit_env_out.data - offset) return NULL;
    manual_ask_audit_env_out.pending = true;
    manual_ask_audit_env_out.pending_kind = kind;
    manual_ask_audit_env_out.pending_len = len;
    manual_ask_audit_env_out.pending_offset = offset;
    manual_ask_audit_env_out.used = offset + len;
    return manual_ask_audit_env_out.data + offset;
}

static void manual_ask_audit_env_commit(ev_out *out) {
    uint32_t slot;
    (void)out;
    manual_ask_audit_env_out.commit_calls += 1u;
    if (!manual_ask_audit_env_out.pending) return;
    slot = manual_ask_audit_env_out.event_count;
    if (slot < 8u) {
        manual_ask_audit_env_out.kinds[slot] = manual_ask_audit_env_out.pending_kind;
        manual_ask_audit_env_out.lens[slot] = manual_ask_audit_env_out.pending_len;
        manual_ask_audit_env_out.offsets[slot] = manual_ask_audit_env_out.pending_offset;
        manual_ask_audit_env_out.event_count = slot + 1u;
    }
    manual_ask_audit_env_out.pending = false;
}

static void *manual_ask_audit_env_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = manual_ask_audit_env_out.scratch_bytes;
    if (manual_ask_audit_env_out.scratch_null) return NULL;
    return &manual_ask_audit_env_scratch_area;
}

static const ev_out_ops manual_ask_audit_env_out_ops = {
    .reserve = manual_ask_audit_env_reserve,
    .commit = manual_ask_audit_env_commit,
    .scratch = manual_ask_audit_env_scratch,
};

static ev_out manual_ask_audit_env_make_out(void) {
    ev_out out = {.ops = &manual_ask_audit_env_out_ops, .host = NULL};
    return out;
}

static void manual_ask_audit_env_out_reset(void) {
    memset(&manual_ask_audit_env_out, 0, sizeof manual_ask_audit_env_out);
    manual_ask_audit_env_out.reserve_allowed = true;
    manual_ask_audit_env_out.scratch_bytes = (uint32_t)sizeof manual_ask_audit_env_scratch_area;
}

static ev_view manual_ask_audit_env_view(const unsigned char *tail, uint32_t tail_bytes) {
    manual_ask_audit_env_reads[0] = (ev_view_read){
        .state = manual_ask_bench_state(), .bytes = (uint32_t)sizeof(manual_ask_state)};
    manual_ask_audit_env_reads[1] = (ev_view_read){
        .state = manual_ask_bench_manual(), .bytes = (uint32_t)sizeof(manual_state)};
    manual_ask_audit_env_reads[2] = (ev_view_read){
        .state = manual_ask_bench_owners(), .bytes = (uint32_t)sizeof(desk_setup_state)};
    manual_ask_audit_env_reads[3] = (ev_view_read){
        .state = manual_ask_bench_content(), .bytes = (uint32_t)sizeof(posting_content_state)};
    return (ev_view){.reads = manual_ask_audit_env_reads, .slots = NULL, .tail = tail,
                     .blob = NULL, .host = NULL, .read_count = 4u, .tail_bytes = tail_bytes,
                     .slot_count = 0u, .system = 7u, .base = ASSIST_SCOPE * EV_SCOPE_KINDS, .reserved = 0u};
}

static void manual_ask_audit_env_call(const ev_view *view, const ev_head *head, const call_request *req,
                                      ev_out *out) {
    memcpy(manual_ask_audit_env_request, req, sizeof *req);
    manual_ask_module.handlers[0].handle(view, head, manual_ask_audit_env_request, out);
}

static void manual_ask_audit_env_invoke(const ev_view *view, const call_request *req, ev_out *out) {
    ev_head head = {.kind = ASSIST_CALL_ASKED, .len = 32u,
                    .time_us = (int64_t)MANUAL_ASK_BENCH_START_UTC * 1000000};
    manual_ask_audit_env_call(view, &head, req, out);
}

static uint32_t manual_ask_audit_env_count(uint16_t kind) {
    uint32_t total = 0u;
    for (uint32_t idx = 0u; idx < manual_ask_audit_env_out.event_count; idx++) {
        if (manual_ask_audit_env_out.kinds[idx] == kind) total += 1u;
    }
    return total;
}

static bool manual_ask_audit_env_audit(assist_manual_audited *out) {
    for (uint32_t idx = 0u; idx < manual_ask_audit_env_out.event_count; idx++) {
        if (manual_ask_audit_env_out.kinds[idx] != ASSIST_MANUAL_AUDITED) continue;
        if (manual_ask_audit_env_out.lens[idx] != sizeof *out) continue;
        memcpy(out, manual_ask_audit_env_out.data + manual_ask_audit_env_out.offsets[idx], sizeof *out);
        return true;
    }
    return false;
}

static bool manual_ask_audit_env_reply(call_reply *fixed, char **text) {
    core_buf_t buf;
    uint32_t tail_bytes;
    for (uint32_t idx = 0u; idx < manual_ask_audit_env_out.event_count; idx++) {
        if (manual_ask_audit_env_out.kinds[idx] != ASSIST_CALL_REPLY) continue;
        if (manual_ask_audit_env_out.lens[idx] < sizeof *fixed) return false;
        memcpy(fixed, manual_ask_audit_env_out.data + manual_ask_audit_env_out.offsets[idx], sizeof *fixed);
        if (!core_buf_init(&buf, manual_ask_audit_env_reply_buffer, sizeof manual_ask_audit_env_reply_buffer - 1u)) return false;
        tail_bytes = manual_ask_audit_env_out.lens[idx] - (uint32_t)sizeof *fixed;
        if (rows_render(manual_ask_audit_env_out.data + manual_ask_audit_env_out.offsets[idx] + sizeof *fixed,
                        tail_bytes, &buf) != ROWS_RENDERED) return false;
        manual_ask_audit_env_reply_buffer[core_buf_len(&buf)] = '\0';
        *text = manual_ask_audit_env_reply_buffer;
        return true;
    }
    return false;
}

typedef struct manual_ask_audit_env_expect {
    uint32_t events;
    const char *reply;
    uint8_t outcome;
    uint8_t reason;
} manual_ask_audit_env_expect;

static const manual_ask_audit_env_expect manual_ask_audit_env_unavailable = {
    .events = 2u, .reply = "unavailable", .outcome = ASSIST_AUDIT_REFUSED,
    .reason = MANUAL_ASK_REASON_UNAVAILABLE
};
static const manual_ask_audit_env_expect manual_ask_audit_env_unavailable_after_part = {
    .events = 3u, .reply = "unavailable", .outcome = ASSIST_AUDIT_REFUSED,
    .reason = MANUAL_ASK_REASON_UNAVAILABLE
};
static const manual_ask_audit_env_expect manual_ask_audit_env_bad_args = {
    .events = 2u, .reply = "invalid_argument", .outcome = ASSIST_AUDIT_INVALID,
    .reason = MANUAL_ASK_REASON_BAD_ARGS
};

static void manual_ask_audit_env_expect_reply(ctest_t *test, const ev_view *view, const call_request *req,
                                              const manual_ask_audit_env_expect *spec) {
    assist_manual_audited audit = {0};
    call_reply fixed;
    char *text = NULL;
    ev_out out = manual_ask_audit_env_make_out();
    manual_ask_audit_mark_state();
    manual_ask_audit_env_invoke(view, req, &out);
    CHECK_EQ_U64(test, manual_ask_audit_env_out.event_count, spec->events);
    CHECK_EQ_U64(test, manual_ask_audit_env_count(ASSIST_MANUAL_AUDITED), 1u);
    CHECK_EQ_U64(test, manual_ask_audit_env_count(ASSIST_CALL_REPLY), 1u);
    CHECK(test, manual_ask_audit_env_audit(&audit));
    CHECK_EQ_U64(test, audit.outcome, spec->outcome);
    CHECK_EQ_U64(test, audit.reason, spec->reason);
    CHECK_EQ_U64(test, audit.action, (uint64_t)(req->ticket.tool - MANUAL_ASK_TOOL_BASE));
    CHECK(test, manual_ask_audit_env_reply(&fixed, &text));
    CHECK_EQ_U64(test, fixed.is_error, 1u);
    CHECK_EQ_STR(test, text, spec->reply);
    CHECK(test, manual_ask_audit_state_same());
}

static call_request manual_ask_audit_env_request_for(uint16_t tool) {
    return (call_request){.ticket = {.conn = 7u, .person = MANUAL_ASK_BENCH_EDITOR, .tool = tool,
                                     .caller = CALL_CALLER_PERSON},
                          .starts = 100u, .address = {.system = 7u, .slot = ASSIST_SCOPE},
                          .args_bytes = 2u};
}

static void manual_ask_audit_env_open_args_view(ev_view *view, const char *args, uint32_t *len) {
    *len = (uint32_t)strlen(args);
    *view = manual_ask_audit_env_view((const unsigned char *)args, *len);
}

static void manual_ask_audit_env_expect_drop(ctest_t *test, const call_request *req) {
    ev_view view = manual_ask_audit_env_view((const unsigned char *)"{ }", 2u);
    ev_out out = manual_ask_audit_env_make_out();
    manual_ask_audit_mark_state();
    manual_ask_audit_env_out_reset();
    manual_ask_audit_env_invoke(&view, req, &out);
    CHECK_EQ_U64(test, manual_ask_audit_env_out.event_count, 0u);
    CHECK_EQ_U64(test, manual_ask_audit_env_out.reserve_calls, 0u);
    CHECK(test, manual_ask_audit_state_same());
}

static void t_manual_ask_audit_direct_ticket_reserved_dropped(ctest_t *test) {
    call_request req = manual_ask_audit_env_request_for(8u);
    req.ticket.reserved = 1u;
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_env_bench));
    manual_ask_audit_env_expect_drop(test, &req);
}

static void t_manual_ask_audit_direct_args_bytes_65473_dropped(ctest_t *test) {
    call_request req = manual_ask_audit_env_request_for(8u);
    req.args_bytes = 65473u;
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_env_bench));
    manual_ask_audit_env_expect_drop(test, &req);
}

static void t_manual_ask_audit_direct_null_view_dropped(ctest_t *test) {
    call_request req = manual_ask_audit_env_request_for(8u);
    ev_head head = {.kind = ASSIST_CALL_ASKED, .len = 32u, .time_us = 100};
    ev_out out = manual_ask_audit_env_make_out();
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_env_bench));
    manual_ask_audit_mark_state();
    manual_ask_audit_env_out_reset();
    manual_ask_audit_env_call(NULL, &head, &req, &out);
    CHECK_EQ_U64(test, manual_ask_audit_env_out.event_count, 0u);
    CHECK_EQ_U64(test, manual_ask_audit_env_out.reserve_calls, 0u);
    CHECK(test, manual_ask_audit_state_same());
}

static void t_manual_ask_audit_direct_null_head_dropped(ctest_t *test) {
    call_request req = manual_ask_audit_env_request_for(8u);
    ev_view view = manual_ask_audit_env_view((const unsigned char *)"{}", 2u);
    ev_out out = manual_ask_audit_env_make_out();
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_env_bench));
    manual_ask_audit_mark_state();
    manual_ask_audit_env_out_reset();
    manual_ask_audit_env_call(&view, NULL, &req, &out);
    CHECK_EQ_U64(test, manual_ask_audit_env_out.event_count, 0u);
    CHECK_EQ_U64(test, manual_ask_audit_env_out.reserve_calls, 0u);
    CHECK(test, manual_ask_audit_state_same());
}

static void t_manual_ask_audit_direct_null_out_dropped(ctest_t *test) {
    call_request req = manual_ask_audit_env_request_for(8u);
    ev_view view = manual_ask_audit_env_view((const unsigned char *)"{}", 2u);
    ev_head head = {.kind = ASSIST_CALL_ASKED, .len = 32u, .time_us = 100};
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_env_bench));
    manual_ask_audit_mark_state();
    manual_ask_audit_env_out_reset();
    manual_ask_audit_env_call(&view, &head, &req, NULL);
    CHECK_EQ_U64(test, manual_ask_audit_env_out.event_count, 0u);
    CHECK_EQ_U64(test, manual_ask_audit_env_out.reserve_calls, 0u);
    CHECK(test, manual_ask_audit_state_same());
}

static void t_manual_ask_audit_direct_scratch_null_unavailable(ctest_t *test) {
    call_request req = manual_ask_audit_env_request_for(8u);
    ev_view view = manual_ask_audit_env_view((const unsigned char *)"{}", 2u);
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_env_bench));
    manual_ask_audit_env_out_reset();
    manual_ask_audit_env_out.scratch_null = true;
    manual_ask_audit_env_expect_reply(test, &view, &req, &manual_ask_audit_env_unavailable);
}

static void t_manual_ask_audit_direct_scratch_small_unavailable(ctest_t *test) {
    call_request req = manual_ask_audit_env_request_for(8u);
    ev_view view = manual_ask_audit_env_view((const unsigned char *)"{}", 2u);
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_env_bench));
    manual_ask_audit_env_out_reset();
    manual_ask_audit_env_out.scratch_bytes = 1u;
    manual_ask_audit_env_expect_reply(test, &view, &req, &manual_ask_audit_env_unavailable);
}

static void t_manual_ask_audit_direct_state_missing_unavailable(ctest_t *test) {
    call_request req = manual_ask_audit_env_request_for(8u);
    uint32_t missing;
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_env_bench));
    for (missing = 0u; missing < 4u; missing++) {
        ev_view view = manual_ask_audit_env_view((const unsigned char *)"{}", 2u);
        manual_ask_audit_env_reads[missing].state = NULL;
        manual_ask_audit_env_out_reset();
        manual_ask_audit_env_expect_reply(test, &view, &req, &manual_ask_audit_env_unavailable);
    }
}

static void t_manual_ask_audit_direct_tail_mismatch_invalid_argument(ctest_t *test) {
    call_request req = manual_ask_audit_env_request_for(8u);
    ev_view view = manual_ask_audit_env_view((const unsigned char *)"{}", 2u);
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_env_bench));
    req.args_bytes = 3u;
    manual_ask_audit_env_out_reset();
    manual_ask_audit_env_expect_reply(test, &view, &req, &manual_ask_audit_env_bad_args);
}

static void t_manual_ask_audit_direct_tail_null_invalid_argument(ctest_t *test) {
    call_request req = manual_ask_audit_env_request_for(8u);
    ev_view view = manual_ask_audit_env_view(NULL, 0u);
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_env_bench));
    req.args_bytes = 0u;
    manual_ask_audit_env_out_reset();
    manual_ask_audit_env_expect_reply(test, &view, &req, &manual_ask_audit_env_bad_args);
}

static void t_manual_ask_audit_direct_invalid_json_invalid_argument(ctest_t *test) {
    call_request req = manual_ask_audit_env_request_for(8u);
    ev_view view = manual_ask_audit_env_view((const unsigned char *)"{", 1u);
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_env_bench));
    req.args_bytes = 1u;
    manual_ask_audit_env_out_reset();
    manual_ask_audit_env_expect_reply(test, &view, &req, &manual_ask_audit_env_bad_args);
}

static void t_manual_ask_audit_direct_emit_reserve_failure_refusal(ctest_t *test) {
    call_request req = manual_ask_audit_env_request_for(8u);
    ev_view view = manual_ask_audit_env_view((const unsigned char *)"{}", 2u);
    ev_out out = manual_ask_audit_env_make_out();
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_env_bench));
    manual_ask_audit_mark_state();
    manual_ask_audit_env_out_reset();
    manual_ask_audit_env_out.reserve_allowed = false;
    manual_ask_audit_env_invoke(&view, &req, &out);
    CHECK_EQ_U64(test, manual_ask_audit_env_out.reserve_calls, 2u);
    CHECK_EQ_U64(test, manual_ask_audit_env_out.event_count, 0u);
    CHECK(test, manual_ask_audit_state_same());
}

static void t_manual_ask_audit_direct_pack_blob_part_reserve_failure(ctest_t *test) {
    manual_ask_bench_pack_spec spec = {.num = 13u, .channel = 6u, .approved = 1u,
                                       .due_utc = 1800000200, .text = "Body", .site_name = "board"};
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    char hex[33];
    char args[96];
    ev_view view;
    uint32_t args_len = 0u;
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_env_bench));
    CHECK(test, manual_ask_bench_seed_pack(&spec, pub_id, post_id));
    manual_ask_bench_hex(pub_id, ASSIST_ID_BYTES, hex);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"}", hex);
    manual_ask_audit_env_open_args_view(&view, args, &args_len);
    manual_ask_audit_env_out_reset();
    manual_ask_audit_env_out.fail_reserve_at = 1u;
    {
        call_request req = manual_ask_audit_env_request_for(9u);
        req.args_bytes = args_len;
        manual_ask_audit_env_expect_reply(test, &view, &req, &manual_ask_audit_env_unavailable);
    }
}

static void t_manual_ask_audit_direct_pack_blob_close_reserve_failure(ctest_t *test) {
    manual_ask_bench_pack_spec spec = {.num = 14u, .channel = 6u, .approved = 1u,
                                       .due_utc = 1800000200, .text = "Body", .site_name = "board"};
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    char hex[33];
    char args[96];
    ev_view view;
    uint32_t args_len = 0u;
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_env_bench));
    CHECK(test, manual_ask_bench_seed_pack(&spec, pub_id, post_id));
    manual_ask_bench_hex(pub_id, ASSIST_ID_BYTES, hex);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"}", hex);
    manual_ask_audit_env_open_args_view(&view, args, &args_len);
    manual_ask_audit_env_out_reset();
    manual_ask_audit_env_out.fail_reserve_at = 2u;
    {
        call_request req = manual_ask_audit_env_request_for(9u);
        req.args_bytes = args_len;
        manual_ask_audit_env_expect_reply(test, &view, &req,
                                              &manual_ask_audit_env_unavailable_after_part);
    }
    CHECK_EQ_U64(test, manual_ask_audit_env_out.kinds[0], ASSIST_IO_BLOB_PART);
}

static void t_manual_ask_audit_direct_link_reserve_failure_dropped(ctest_t *test) {
    manual_ask_bench_pack_spec spec = {.num = 15u, .channel = 6u, .approved = 1u,
                                       .due_utc = 1800000300, .text = "Body", .site_name = "board"};
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    char hex[33];
    char args[160];
    ev_view view;
    uint32_t args_len = 0u;
    ev_out out = manual_ask_audit_env_make_out();
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_env_bench));
    CHECK(test, manual_ask_bench_seed_pack(&spec, pub_id, post_id));
    manual_ask_bench_hex(pub_id, ASSIST_ID_BYTES, hex);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"url\":\"https://board.example/p\"}", hex);
    {
        call_request req = manual_ask_audit_env_request_for(10u);
        req.args_bytes = args_len;
        manual_ask_audit_mark_state();
        manual_ask_audit_env_out_reset();
        manual_ask_audit_env_out.fail_reserve_at = 1u;
        manual_ask_audit_env_open_args_view(&view, args, &args_len);
        req.args_bytes = args_len;
        manual_ask_audit_env_invoke(&view, &req, &out);
        CHECK_EQ_U64(test, manual_ask_audit_env_out.reserve_calls, 1u);
        CHECK_EQ_U64(test, manual_ask_audit_env_out.event_count, 0u);
        CHECK(test, manual_ask_audit_state_same());
    }
}

static void t_manual_ask_audit_direct_close_reserve_failure_dropped(ctest_t *test) {
    manual_ask_bench_pack_spec spec = {.num = 16u, .channel = 6u, .approved = 1u,
                                       .due_utc = 1800000400, .text = "Body", .site_name = "board"};
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    char hex[33];
    char args[96];
    ev_view view;
    uint32_t args_len = 0u;
    ev_out out = manual_ask_audit_env_make_out();
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_env_bench));
    CHECK(test, manual_ask_bench_seed_pack(&spec, pub_id, post_id));
    manual_ask_bench_hex(pub_id, ASSIST_ID_BYTES, hex);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"close_reason\":2}", hex);
    manual_ask_audit_env_open_args_view(&view, args, &args_len);
    {
        call_request req = manual_ask_audit_env_request_for(11u);
        req.args_bytes = args_len;
        manual_ask_audit_mark_state();
        manual_ask_audit_env_out_reset();
        manual_ask_audit_env_out.fail_reserve_at = 1u;
        manual_ask_audit_env_invoke(&view, &req, &out);
        CHECK_EQ_U64(test, manual_ask_audit_env_out.reserve_calls, 1u);
        CHECK_EQ_U64(test, manual_ask_audit_env_out.event_count, 0u);
        CHECK(test, manual_ask_audit_state_same());
    }
}

static void t_manual_ask_audit_direct_reply_reserve_failure_audit_only(ctest_t *test) {
    call_request req = manual_ask_audit_env_request_for(8u);
    ev_view view = manual_ask_audit_env_view((const unsigned char *)"{}", 2u);
    ev_out out = manual_ask_audit_env_make_out();
    assist_manual_audited audit;
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_env_bench));
    manual_ask_audit_mark_state();
    manual_ask_audit_env_out_reset();
    manual_ask_audit_env_out.fail_reserve_at = 2u;
    manual_ask_audit_env_invoke(&view, &req, &out);
    CHECK_EQ_U64(test, manual_ask_audit_env_out.event_count, 1u);
    CHECK_EQ_U64(test, manual_ask_audit_env_out.kinds[0], ASSIST_MANUAL_AUDITED);
    CHECK(test, manual_ask_audit_env_audit(&audit));
    CHECK_EQ_U64(test, audit.outcome, ASSIST_AUDIT_ALLOWED);
    CHECK(test, manual_ask_audit_state_same());
}

CTEST_SUITE("manual_ask_audit_envelope",
            {"direct_ticket_reserved_dropped", t_manual_ask_audit_direct_ticket_reserved_dropped},
            {"direct_args_bytes_65473_dropped", t_manual_ask_audit_direct_args_bytes_65473_dropped},
            {"direct_null_view_dropped", t_manual_ask_audit_direct_null_view_dropped},
            {"direct_null_head_dropped", t_manual_ask_audit_direct_null_head_dropped},
            {"direct_null_out_dropped", t_manual_ask_audit_direct_null_out_dropped},
            {"direct_scratch_null_unavailable", t_manual_ask_audit_direct_scratch_null_unavailable},
            {"direct_scratch_small_unavailable", t_manual_ask_audit_direct_scratch_small_unavailable},
            {"direct_state_missing_unavailable", t_manual_ask_audit_direct_state_missing_unavailable},
            {"direct_tail_mismatch_invalid_argument", t_manual_ask_audit_direct_tail_mismatch_invalid_argument},
            {"direct_tail_null_invalid_argument", t_manual_ask_audit_direct_tail_null_invalid_argument},
            {"direct_invalid_json_invalid_argument", t_manual_ask_audit_direct_invalid_json_invalid_argument},
            {"direct_emit_reserve_failure_refusal", t_manual_ask_audit_direct_emit_reserve_failure_refusal},
            {"direct_pack_blob_part_reserve_failure",
             t_manual_ask_audit_direct_pack_blob_part_reserve_failure},
            {"direct_pack_blob_close_reserve_failure",
             t_manual_ask_audit_direct_pack_blob_close_reserve_failure},
            {"direct_link_reserve_failure_dropped", t_manual_ask_audit_direct_link_reserve_failure_dropped},
            {"direct_close_reserve_failure_dropped", t_manual_ask_audit_direct_close_reserve_failure_dropped},
            {"direct_reply_reserve_failure_audit_only",
             t_manual_ask_audit_direct_reply_reserve_failure_audit_only})
