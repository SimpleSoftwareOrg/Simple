#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/assist/desk_ask/tests/desk_ask_bench.h"

typedef struct desk_ask_audit_envelope_flags {
    bool allow_reserve;
    bool scratch_null;
    uint8_t pad[2];
    uint32_t scratch_bytes;
} desk_ask_audit_envelope_flags;

typedef struct desk_ask_audit_envelope_out_state {
    uint32_t reserve_calls;
    uint32_t commit_calls;
    uint32_t event_count;
    uint32_t used;
    uint32_t pending_offset;
    uint32_t pending_len;
    uint16_t pending_kind;
    bool pending;
    desk_ask_audit_envelope_flags flags;
    uint16_t kinds[8];
    uint32_t lens[8];
    uint32_t offsets[8];
    unsigned char data[4096];
} desk_ask_audit_envelope_out_state;

static desk_ask_bench desk_ask_audit_envelope_bench;
static desk_ask_audit_envelope_out_state desk_ask_audit_envelope_out;
static ev_view_read desk_ask_audit_envelope_reads[3];
static desk_ask_scratch desk_ask_audit_envelope_scratch_area;
static unsigned char desk_ask_audit_envelope_request_bytes[sizeof(call_request)];
static char desk_ask_audit_envelope_rendered[DESK_ASK_JSON_BYTES];
static const unsigned char desk_ask_audit_envelope_json[2] = {'{', '}'};
static const unsigned char desk_ask_audit_envelope_json_pad[3] = {'{', '}', ' '};
static const unsigned char desk_ask_audit_envelope_json_bad[1] = {'{'};
static const unsigned char desk_ask_audit_envelope_json_array[2] = {'[', ']'};

static unsigned char *desk_ask_audit_envelope_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    (void)out;
    desk_ask_audit_envelope_out.reserve_calls += 1u;
    if (!desk_ask_audit_envelope_out.flags.allow_reserve) return NULL;
    if (desk_ask_audit_envelope_out.event_count >= 8u) return NULL;
    if (desk_ask_audit_envelope_out.used > sizeof desk_ask_audit_envelope_out.data) return NULL;
    if (len > sizeof desk_ask_audit_envelope_out.data - desk_ask_audit_envelope_out.used) return NULL;
    desk_ask_audit_envelope_out.pending = true;
    desk_ask_audit_envelope_out.pending_kind = kind;
    desk_ask_audit_envelope_out.pending_len = len;
    desk_ask_audit_envelope_out.pending_offset = desk_ask_audit_envelope_out.used;
    desk_ask_audit_envelope_out.used += len;
    return desk_ask_audit_envelope_out.data + desk_ask_audit_envelope_out.pending_offset;
}

static void desk_ask_audit_envelope_commit(ev_out *out) {
    uint32_t slot;
    (void)out;
    desk_ask_audit_envelope_out.commit_calls += 1u;
    if (!desk_ask_audit_envelope_out.pending) return;
    slot = desk_ask_audit_envelope_out.event_count;
    if (slot < 8u) {
        desk_ask_audit_envelope_out.kinds[slot] = desk_ask_audit_envelope_out.pending_kind;
        desk_ask_audit_envelope_out.lens[slot] = desk_ask_audit_envelope_out.pending_len;
        desk_ask_audit_envelope_out.offsets[slot] = desk_ask_audit_envelope_out.pending_offset;
        desk_ask_audit_envelope_out.event_count = slot + 1u;
    }
    desk_ask_audit_envelope_out.pending = false;
}

static void *desk_ask_audit_envelope_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = desk_ask_audit_envelope_out.flags.scratch_bytes;
    if (desk_ask_audit_envelope_out.flags.scratch_null) return NULL;
    return &desk_ask_audit_envelope_scratch_area;
}

static const ev_out_ops desk_ask_audit_envelope_out_ops = {
    .reserve = desk_ask_audit_envelope_reserve,
    .commit = desk_ask_audit_envelope_commit,
    .scratch = desk_ask_audit_envelope_scratch,
};

static ev_out desk_ask_audit_envelope_make_out(void) {
    return (ev_out){.ops = &desk_ask_audit_envelope_out_ops, .host = NULL};
}

static ev_head desk_ask_audit_envelope_head(int64_t time_us) {
    return (ev_head){.kind = ASSIST_CALL_ASKED, .len = CALL_REQUEST_BYTES, .time_us = time_us};
}

static void desk_ask_audit_envelope_reset_out(void) {
    memset(&desk_ask_audit_envelope_out, 0, sizeof desk_ask_audit_envelope_out);
    desk_ask_audit_envelope_out.flags.allow_reserve = true;
    desk_ask_audit_envelope_out.flags.scratch_bytes = sizeof desk_ask_audit_envelope_scratch_area;
}

static void desk_ask_audit_envelope_open(ctest_t *test) {
    CHECK(test, desk_ask_bench_open(&desk_ask_audit_envelope_bench));
    CHECK_EQ_I64(test, desk_ask_bench_set_caller(&desk_ask_audit_envelope_bench,
                                                 DESK_ASK_BENCH_WORKER, 1u), EVTEST_OK);
    desk_ask_audit_envelope_reset_out();
}

static ev_view desk_ask_audit_envelope_view(const unsigned char *tail, uint32_t tail_bytes) {
    desk_ask_audit_envelope_reads[0] = (ev_view_read){
        .state = desk_ask_bench_state(), .bytes = sizeof(desk_ask_state)};
    desk_ask_audit_envelope_reads[1] = (ev_view_read){
        .state = desk_ask_bench_jobs(), .bytes = sizeof(desk_jobs_state)};
    desk_ask_audit_envelope_reads[2] = (ev_view_read){
        .state = desk_ask_bench_content(), .bytes = sizeof(posting_content_state)};
    return (ev_view){.reads = desk_ask_audit_envelope_reads, .slots = NULL, .tail = tail,
                     .blob = NULL, .host = NULL, .read_count = 3u, .tail_bytes = tail_bytes,
                     .slot_count = 0u, .system = 7u, .base = ASSIST_SCOPE * EV_SCOPE_KINDS,
                     .reserved = 0u};
}

static call_request desk_ask_audit_envelope_request(uint16_t tool, const char *args) {
    size_t length = args != NULL ? strlen(args) : 0u;
    uint32_t bytes = 0u;
    memcpy(&bytes, &length, sizeof bytes);
    return (call_request){.ticket = {.conn = 33u, .person = DESK_ASK_BENCH_WORKER,
                                     .tool = tool, .caller = 4u, .reserved = 0u},
                          .starts = 100u, .address = {.system = 7u, .slot = ASSIST_SCOPE},
                          .args_bytes = bytes};
}

static void desk_ask_audit_envelope_invoke(const ev_view *view, const ev_head *head,
                                           const call_request *req, ev_out *out) {
    memcpy(desk_ask_audit_envelope_request_bytes, req, sizeof *req);
    desk_ask_module.handlers[0].handle(view, head, desk_ask_audit_envelope_request_bytes, out);
}

static void desk_ask_audit_envelope_run(const call_request *req, const unsigned char *tail,
                                        uint32_t tail_bytes) {
    ev_view view = desk_ask_audit_envelope_view(tail, tail_bytes);
    ev_head head = desk_ask_audit_envelope_head(1000000);
    ev_out out = desk_ask_audit_envelope_make_out();
    desk_ask_audit_envelope_invoke(&view, &head, req, &out);
}

static bool desk_ask_audit_envelope_find(uint16_t kind, uint32_t *out_index) {
    uint32_t idx;
    for (idx = 0u; idx < desk_ask_audit_envelope_out.event_count; idx++) {
        if (desk_ask_audit_envelope_out.kinds[idx] == kind) {
            *out_index = idx;
            return true;
        }
    }
    return false;
}

static void desk_ask_audit_envelope_check_reply(ctest_t *test, const char *text, uint8_t is_error) {
    uint32_t index = 0u;
    call_reply reply;
    core_buf_t out_buf;
    const unsigned char *payload;
    CHECK(test, desk_ask_audit_envelope_find(ASSIST_CALL_REPLY, &index));
    CHECK(test, desk_ask_audit_envelope_out.lens[index] >= CALL_REPLY_BYTES);
    payload = desk_ask_audit_envelope_out.data + desk_ask_audit_envelope_out.offsets[index];
    memcpy(&reply, payload, sizeof reply);
    CHECK_EQ_U64(test, reply.is_error, is_error);
    CHECK(test, core_buf_init(&out_buf, desk_ask_audit_envelope_rendered,
                              sizeof desk_ask_audit_envelope_rendered - 1u));
    CHECK_EQ_I64(test, rows_render(payload + CALL_REPLY_BYTES,
                                   desk_ask_audit_envelope_out.lens[index] - CALL_REPLY_BYTES,
                                   &out_buf), ROWS_RENDERED);
    desk_ask_audit_envelope_rendered[out_buf.len] = '\0';
    CHECK_EQ_STR(test, desk_ask_audit_envelope_rendered, text);
}

static void desk_ask_audit_envelope_check_audit(ctest_t *test, uint16_t kind,
                                                uint8_t outcome, uint8_t reason) {
    uint32_t index = 0u;
    uint8_t audit_outcome = 0u;
    uint8_t audit_reason = 0u;
    const unsigned char *payload;
    CHECK(test, desk_ask_audit_envelope_find(kind, &index));
    payload = desk_ask_audit_envelope_out.data + desk_ask_audit_envelope_out.offsets[index];
    if (kind == ASSIST_DESK_AUDITED) {
        assist_desk_audited audit;
        memcpy(&audit, payload, sizeof audit);
        audit_outcome = audit.outcome;
        audit_reason = audit.reason;
    } else {
        assist_desk_blob_audited audit;
        memcpy(&audit, payload, sizeof audit);
        audit_outcome = audit.outcome;
        audit_reason = audit.reason;
    }
    CHECK_EQ_U64(test, audit_outcome, outcome);
    CHECK_EQ_U64(test, audit_reason, reason);
}

static void desk_ask_audit_envelope_expect(ctest_t *test, const char *text,
                                           uint8_t outcome, uint8_t reason) {
    CHECK_EQ_U64(test, desk_ask_audit_envelope_out.event_count, 2u);
    desk_ask_audit_envelope_check_reply(test, text, 1u);
    desk_ask_audit_envelope_check_audit(test, ASSIST_DESK_AUDITED, outcome, reason);
}

static void desk_ask_audit_envelope_drop(ctest_t *test, const call_request *req) {
    desk_ask_audit_envelope_open(test);
    desk_ask_audit_envelope_run(req, desk_ask_audit_envelope_json, 2u);
    CHECK_EQ_U64(test, desk_ask_audit_envelope_out.event_count, 0u);
    CHECK_EQ_U64(test, desk_ask_audit_envelope_out.reserve_calls, 0u);
}

static void t_desk_ask_audit_envelope_ticket_tool_160_dropped(ctest_t *test) {
    call_request req = desk_ask_audit_envelope_request(0u, "{}");
    req.ticket.tool = 160u;
    desk_ask_audit_envelope_drop(test, &req);
}

static void t_desk_ask_audit_envelope_ticket_reserved_dropped(ctest_t *test) {
    call_request req = desk_ask_audit_envelope_request(0u, "{}");
    req.ticket.reserved = 1u;
    desk_ask_audit_envelope_drop(test, &req);
}

static void t_desk_ask_audit_envelope_ticket_caller_zero_dropped(ctest_t *test) {
    call_request req = desk_ask_audit_envelope_request(0u, "{}");
    req.ticket.caller = 0u;
    desk_ask_audit_envelope_drop(test, &req);
}

static void t_desk_ask_audit_envelope_ticket_caller_six_dropped(ctest_t *test) {
    call_request req = desk_ask_audit_envelope_request(0u, "{}");
    req.ticket.caller = 6u;
    desk_ask_audit_envelope_drop(test, &req);
}

static void t_desk_ask_audit_envelope_ticket_caller_five_refused(ctest_t *test) {
    call_request req = desk_ask_audit_envelope_request(0u, "{}");
    req.ticket.caller = 5u;
    desk_ask_audit_envelope_open(test);
    desk_ask_audit_envelope_run(&req, desk_ask_audit_envelope_json, 2u);
    desk_ask_audit_envelope_expect(test, "not_allowed", 2u, 1u);
}

static void t_desk_ask_audit_envelope_ticket_caller_two_refused(ctest_t *test) {
    call_request req = desk_ask_audit_envelope_request(0u, "{}");
    req.ticket.caller = 2u;
    desk_ask_audit_envelope_open(test);
    desk_ask_audit_envelope_run(&req, desk_ask_audit_envelope_json, 2u);
    desk_ask_audit_envelope_expect(test, "not_allowed", 2u, 1u);
}

static void t_desk_ask_audit_envelope_args_bytes_over_max_dropped(ctest_t *test) {
    call_request req = desk_ask_audit_envelope_request(0u, "{}");
    req.args_bytes = CALL_ARGS_MAX + 1u;
    desk_ask_audit_envelope_drop(test, &req);
}

static void t_desk_ask_audit_envelope_address_system_zero_dropped(ctest_t *test) {
    call_request req = desk_ask_audit_envelope_request(0u, "{}");
    req.address.system = 0u;
    desk_ask_audit_envelope_drop(test, &req);
}

static void t_desk_ask_audit_envelope_address_system_seventeen_dropped(ctest_t *test) {
    call_request req = desk_ask_audit_envelope_request(0u, "{}");
    req.address.system = 17u;
    desk_ask_audit_envelope_drop(test, &req);
}

static void t_desk_ask_audit_envelope_address_system_one_dropped(ctest_t *test) {
    call_request req = desk_ask_audit_envelope_request(0u, "{}");
    req.address.system = 1u;
    desk_ask_audit_envelope_drop(test, &req);
}

static void t_desk_ask_audit_envelope_null_view_dropped(ctest_t *test) {
    call_request req = desk_ask_audit_envelope_request(0u, "{}");
    ev_head head = desk_ask_audit_envelope_head(1000000);
    ev_out out = desk_ask_audit_envelope_make_out();
    desk_ask_audit_envelope_open(test);
    desk_ask_audit_envelope_invoke(NULL, &head, &req, &out);
    CHECK_EQ_U64(test, desk_ask_audit_envelope_out.event_count, 0u);
    CHECK_EQ_U64(test, desk_ask_audit_envelope_out.reserve_calls, 0u);
}

static void t_desk_ask_audit_envelope_null_out_dropped(ctest_t *test) {
    call_request req = desk_ask_audit_envelope_request(0u, "{}");
    ev_head head = desk_ask_audit_envelope_head(1000000);
    ev_view view;
    desk_ask_audit_envelope_open(test);
    view = desk_ask_audit_envelope_view(desk_ask_audit_envelope_json, 2u);
    desk_ask_audit_envelope_invoke(&view, &head, &req, NULL);
    CHECK_EQ_U64(test, desk_ask_audit_envelope_out.event_count, 0u);
    CHECK_EQ_U64(test, desk_ask_audit_envelope_out.reserve_calls, 0u);
}

static void t_desk_ask_audit_envelope_open_reader_tail_mismatch_invalid_argument(ctest_t *test) {
    call_request req = desk_ask_audit_envelope_request(0u, "{}");
    desk_ask_audit_envelope_open(test);
    desk_ask_audit_envelope_run(&req, desk_ask_audit_envelope_json_pad, 3u);
    desk_ask_audit_envelope_expect(test, "invalid_argument", 4u, 3u);
}

static void t_desk_ask_audit_envelope_open_reader_tail_null_invalid_argument(ctest_t *test) {
    call_request req = desk_ask_audit_envelope_request(0u, "");
    desk_ask_audit_envelope_open(test);
    desk_ask_audit_envelope_run(&req, NULL, 0u);
    desk_ask_audit_envelope_expect(test, "invalid_argument", 4u, 3u);
}

static void t_desk_ask_audit_envelope_open_reader_invalid_json_invalid_argument(ctest_t *test) {
    call_request req = desk_ask_audit_envelope_request(0u, "{");
    desk_ask_audit_envelope_open(test);
    desk_ask_audit_envelope_run(&req, desk_ask_audit_envelope_json_bad, 1u);
    desk_ask_audit_envelope_expect(test, "invalid_argument", 4u, 3u);
}

static void t_desk_ask_audit_envelope_open_reader_non_object_invalid_argument(ctest_t *test) {
    call_request req = desk_ask_audit_envelope_request(0u, "[]");
    desk_ask_audit_envelope_open(test);
    desk_ask_audit_envelope_run(&req, desk_ask_audit_envelope_json_array, 2u);
    desk_ask_audit_envelope_expect(test, "invalid_argument", 4u, 3u);
}

static void t_desk_ask_audit_envelope_scratch_null_unavailable(ctest_t *test) {
    call_request req = desk_ask_audit_envelope_request(0u, "{}");
    desk_ask_audit_envelope_open(test);
    desk_ask_audit_envelope_out.flags.scratch_null = true;
    desk_ask_audit_envelope_run(&req, desk_ask_audit_envelope_json, 2u);
    desk_ask_audit_envelope_expect(test, "unavailable", 2u, 6u);
}

static void t_desk_ask_audit_envelope_scratch_small_unavailable(ctest_t *test) {
    call_request req = desk_ask_audit_envelope_request(0u, "{}");
    desk_ask_audit_envelope_open(test);
    desk_ask_audit_envelope_out.flags.scratch_bytes = 1u;
    desk_ask_audit_envelope_run(&req, desk_ask_audit_envelope_json, 2u);
    desk_ask_audit_envelope_expect(test, "unavailable", 2u, 6u);
}

static void desk_ask_audit_envelope_missing_state(ctest_t *test, uint32_t read_index) {
    call_request req = desk_ask_audit_envelope_request(0u, "{}");
    ev_head head = desk_ask_audit_envelope_head(1000000);
    ev_out out = desk_ask_audit_envelope_make_out();
    ev_view view;
    desk_ask_audit_envelope_open(test);
    view = desk_ask_audit_envelope_view(desk_ask_audit_envelope_json, 2u);
    desk_ask_audit_envelope_reads[read_index].state = NULL;
    desk_ask_audit_envelope_invoke(&view, &head, &req, &out);
    desk_ask_audit_envelope_expect(test, "unavailable", 2u, 6u);
}

static void t_desk_ask_audit_envelope_state_missing_unavailable(ctest_t *test) {
    desk_ask_audit_envelope_missing_state(test, 0u);
}

static void t_desk_ask_audit_envelope_jobs_missing_unavailable(ctest_t *test) {
    desk_ask_audit_envelope_missing_state(test, 1u);
}

static void t_desk_ask_audit_envelope_content_missing_unavailable(ctest_t *test) {
    desk_ask_audit_envelope_missing_state(test, 2u);
}

static void t_desk_ask_audit_envelope_now_zero_unavailable(ctest_t *test) {
    call_request req = {.ticket = {.conn = 1u, .person = DESK_ASK_BENCH_WORKER,
                                   .tool = 0u, .caller = 4u, .reserved = 0u},
                        .starts = 0u, .address = {.system = 7u, .slot = ASSIST_SCOPE},
                        .args_bytes = 2u};
    assist_desk_audited audit;
    CHECK(test, desk_ask_bench_open(&desk_ask_audit_envelope_bench));
    CHECK_EQ_I64(test, desk_ask_bench_set_caller(&desk_ask_audit_envelope_bench,
                                                 DESK_ASK_BENCH_WORKER, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, desk_ask_bench_ask_raw(&desk_ask_audit_envelope_bench, &req,
                                              core_str_from_cstr("{}"), 0), EVTEST_OK);
    CHECK_EQ_U64(test, desk_ask_audit_envelope_bench.reply_error, 1u);
    CHECK_EQ_STR(test, desk_ask_audit_envelope_bench.reply_text, "unavailable");
    CHECK(test, desk_ask_bench_audit(&desk_ask_audit_envelope_bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, 2u);
    CHECK_EQ_U64(test, audit.reason, 6u);
    CHECK_EQ_U64(test, desk_ask_bench_count(&desk_ask_audit_envelope_bench, ASSIST_JOB_CLAIMED), 0u);
    CHECK(test, desk_ask_bench_records_valid(&desk_ask_audit_envelope_bench));
}

CTEST_SUITE("desk_ask_audit_envelope",
            {"envelope_ticket_tool_160_dropped", t_desk_ask_audit_envelope_ticket_tool_160_dropped},
            {"envelope_ticket_reserved_dropped", t_desk_ask_audit_envelope_ticket_reserved_dropped},
            {"envelope_ticket_caller_zero_dropped", t_desk_ask_audit_envelope_ticket_caller_zero_dropped},
            {"envelope_ticket_caller_six_dropped", t_desk_ask_audit_envelope_ticket_caller_six_dropped},
            {"envelope_ticket_caller_five_refused", t_desk_ask_audit_envelope_ticket_caller_five_refused},
            {"envelope_ticket_caller_two_refused", t_desk_ask_audit_envelope_ticket_caller_two_refused},
            {"envelope_args_bytes_over_max_dropped", t_desk_ask_audit_envelope_args_bytes_over_max_dropped},
            {"envelope_address_system_zero_dropped", t_desk_ask_audit_envelope_address_system_zero_dropped},
            {"envelope_address_system_seventeen_dropped",
             t_desk_ask_audit_envelope_address_system_seventeen_dropped},
            {"envelope_address_system_one_dropped", t_desk_ask_audit_envelope_address_system_one_dropped},
            {"envelope_null_view_dropped", t_desk_ask_audit_envelope_null_view_dropped},
            {"envelope_null_out_dropped", t_desk_ask_audit_envelope_null_out_dropped},
            {"envelope_open_reader_tail_mismatch_invalid_argument",
             t_desk_ask_audit_envelope_open_reader_tail_mismatch_invalid_argument},
            {"envelope_open_reader_tail_null_invalid_argument",
             t_desk_ask_audit_envelope_open_reader_tail_null_invalid_argument},
            {"envelope_open_reader_invalid_json_invalid_argument",
             t_desk_ask_audit_envelope_open_reader_invalid_json_invalid_argument},
            {"envelope_open_reader_non_object_invalid_argument",
             t_desk_ask_audit_envelope_open_reader_non_object_invalid_argument},
            {"envelope_scratch_null_unavailable", t_desk_ask_audit_envelope_scratch_null_unavailable},
            {"envelope_scratch_small_unavailable", t_desk_ask_audit_envelope_scratch_small_unavailable},
            {"envelope_state_missing_unavailable", t_desk_ask_audit_envelope_state_missing_unavailable},
            {"envelope_jobs_missing_unavailable", t_desk_ask_audit_envelope_jobs_missing_unavailable},
            {"envelope_content_missing_unavailable", t_desk_ask_audit_envelope_content_missing_unavailable},
            {"envelope_now_zero_unavailable", t_desk_ask_audit_envelope_now_zero_unavailable})
