#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "posting_ask_audit_kit.h"
#include "systems/posting/editorial/posting_view/posting_view.h"

enum { POSTING_ASK_AUDIT_MOCK_BYTES = 4096, POSTING_ASK_AUDIT_MOCK_EVENTS = 8 };

static unsigned char posting_ask_audit_mock_area[POSTING_ASK_AUDIT_MOCK_BYTES];
static uint32_t posting_ask_audit_mock_used;
static uint16_t posting_ask_audit_mock_kinds[POSTING_ASK_AUDIT_MOCK_EVENTS];
static uint32_t posting_ask_audit_mock_offsets[POSTING_ASK_AUDIT_MOCK_EVENTS];
static uint32_t posting_ask_audit_mock_lengths[POSTING_ASK_AUDIT_MOCK_EVENTS];
static uint32_t posting_ask_audit_mock_count;
static uint16_t posting_ask_audit_mock_open_kind;
static uint32_t posting_ask_audit_mock_open_offset;
static uint32_t posting_ask_audit_mock_open_len;
static bool posting_ask_audit_mock_real_scratch;
static posting_ask_scratch posting_ask_audit_direct_scratch;
static unsigned char posting_ask_audit_direct_payload[CALL_REQUEST_BYTES + 64];

static unsigned char *posting_ask_audit_mock_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    (void)out;
    if (posting_ask_audit_mock_count >= POSTING_ASK_AUDIT_MOCK_EVENTS ||
        len > POSTING_ASK_AUDIT_MOCK_BYTES - posting_ask_audit_mock_used) return NULL;
    posting_ask_audit_mock_open_kind = kind;
    posting_ask_audit_mock_open_offset = posting_ask_audit_mock_used;
    posting_ask_audit_mock_open_len = len;
    posting_ask_audit_mock_used += len;
    return posting_ask_audit_mock_area + posting_ask_audit_mock_open_offset;
}

static void posting_ask_audit_mock_commit(ev_out *out) {
    (void)out;
    if (posting_ask_audit_mock_count >= POSTING_ASK_AUDIT_MOCK_EVENTS) return;
    posting_ask_audit_mock_kinds[posting_ask_audit_mock_count] = posting_ask_audit_mock_open_kind;
    posting_ask_audit_mock_offsets[posting_ask_audit_mock_count] = posting_ask_audit_mock_open_offset;
    posting_ask_audit_mock_lengths[posting_ask_audit_mock_count] = posting_ask_audit_mock_open_len;
    posting_ask_audit_mock_count += 1u;
}

static void *posting_ask_audit_mock_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    if (!posting_ask_audit_mock_real_scratch) {
        if (bytes != NULL) *bytes = 0u;
        return NULL;
    }
    if (bytes != NULL) *bytes = (uint32_t)sizeof posting_ask_audit_direct_scratch;
    return &posting_ask_audit_direct_scratch;
}

static void posting_ask_audit_mock_reset(bool real_scratch) {
    posting_ask_audit_mock_used = 0u;
    posting_ask_audit_mock_count = 0u;
    posting_ask_audit_mock_real_scratch = real_scratch;
}

static const ev_out_ops posting_ask_audit_mock_out_ops = {
    .reserve = posting_ask_audit_mock_reserve,
    .commit = posting_ask_audit_mock_commit,
    .scratch = posting_ask_audit_mock_scratch,
};

static ev_out posting_ask_audit_mock_out(void) {
    return (ev_out){.ops = &posting_ask_audit_mock_out_ops, .host = NULL};
}

static bool posting_ask_audit_mock_get(uint16_t kind, const unsigned char **out_payload, uint32_t *out_len) {
    for (uint32_t idx = 0u; idx < posting_ask_audit_mock_count; idx++) {
        if (posting_ask_audit_mock_kinds[idx] != kind) continue;
        *out_payload = posting_ask_audit_mock_area + posting_ask_audit_mock_offsets[idx];
        *out_len = posting_ask_audit_mock_lengths[idx];
        return true;
    }
    return false;
}

static call_request posting_ask_audit_direct_req(uint16_t tool, uint32_t person) {
    return (call_request){.ticket = {.conn = 11u, .person = person, .tool = tool, .caller = CALL_CALLER_PERSON},
                          .starts = 100u, .address = {.system = 1u, .slot = EDITORIAL_SCOPE}, .args_bytes = 0u};
}

static uint32_t posting_ask_audit_direct_call(const call_request *request, const unsigned char *tail,
                                              uint32_t tail_len) {
    ev_out out = posting_ask_audit_mock_out();
    ev_head head = {.kind = EDITORIAL_CALL_ASKED, .len = (uint32_t)sizeof *request + tail_len, .seq = 1u};
    ev_view view = {.reads = NULL, .read_count = 0u, .tail = tail, .tail_bytes = tail_len, .slot_count = 0u,
                    .system = 1u, .base = EDITORIAL_SCOPE * EV_SCOPE_KINDS};
    memcpy(posting_ask_audit_direct_payload, request, sizeof *request);
    if (tail != NULL && tail_len > 0u) memcpy(posting_ask_audit_direct_payload + sizeof *request, tail, tail_len);
    posting_ask_audit_mock_reset(false);
    posting_ask_module.handlers[0].handle(&view, &head, posting_ask_audit_direct_payload, &out);
    return posting_ask_audit_mock_count;
}

static void t_posting_ask_audit_direct_unavailable_refused(ctest_t *test) {
    call_request request = posting_ask_audit_direct_req(POSTING_TOOL_WAITING, 5u);
    const unsigned char *answer_payload = NULL;
    const unsigned char *audit_payload = NULL;
    uint32_t answer_len = 0u;
    uint32_t audit_len = 0u;
    editorial_posting_answered answer;
    editorial_posting_audited audit;
    posting_ask_audit_open(test);
    posting_ask_audit_grant_editor(test, 5u, 2u);
    posting_ask_audit_snapshot();
    CHECK_EQ_U64(test, posting_ask_audit_direct_call(&request, NULL, 0u), 2u);
    CHECK(test, posting_ask_audit_mock_get(EDITORIAL_POSTING_ANSWERED, &answer_payload, &answer_len));
    CHECK(test, posting_ask_audit_mock_get(EDITORIAL_POSTING_AUDITED, &audit_payload, &audit_len));
    CHECK_EQ_U64(test, answer_len, sizeof answer);
    CHECK_EQ_U64(test, audit_len, sizeof audit);
    memcpy(&answer, answer_payload, sizeof answer);
    memcpy(&audit, audit_payload, sizeof audit);
    CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_BROKEN);
    CHECK_EQ_U64(test, answer.reason, POSTING_REASON_UNAVAILABLE);
    CHECK_EQ_U64(test, audit.outcome, POSTING_AUDIT_REFUSED);
    CHECK_EQ_U64(test, audit.reason, POSTING_REASON_UNAVAILABLE);
    CHECK_EQ_STR(test, posting_view_reason_text(POSTING_REASON_UNAVAILABLE),
                 posting_ask_audit_reason_sentence(POSTING_REASON_UNAVAILABLE));
    posting_ask_audit_state_unchanged(test);
}

static void posting_ask_audit_direct_edit_event(void) {
    editorial_posting_edit_blob event = {.call = posting_ask_audit_direct_req(POSTING_TOOL_EDIT, 5u),
                                         .post_id = {0x10u}, .text_bytes = 1u};
    static unsigned char event_payload[sizeof(editorial_posting_edit_blob)];
    ev_out out = posting_ask_audit_mock_out();
    ev_head head = {.kind = EDITORIAL_POSTING_EDIT_BLOB, .len = sizeof event, .seq = 1u};
    ev_view view = {.reads = NULL, .read_count = 0u, .slot_count = 0u,
                    .system = 1u, .base = EDITORIAL_SCOPE * EV_SCOPE_KINDS};
    memcpy(event_payload, &event, sizeof event);
    posting_ask_audit_mock_reset(false);
    posting_ask_module.handlers[1].handle(&view, &head, event_payload, &out);
}

static void t_posting_ask_audit_direct_edit_unavailable_refused(ctest_t *test) {
    const unsigned char *answer_payload = NULL;
    const unsigned char *audit_payload = NULL;
    uint32_t answer_len = 0u;
    uint32_t audit_len = 0u;
    editorial_posting_answered answer;
    editorial_posting_audited audit;
    posting_ask_audit_open(test);
    posting_ask_audit_snapshot();
    posting_ask_audit_direct_edit_event();
    CHECK_EQ_U64(test, posting_ask_audit_mock_count, 2u);
    CHECK(test, posting_ask_audit_mock_get(EDITORIAL_POSTING_ANSWERED, &answer_payload, &answer_len));
    CHECK(test, posting_ask_audit_mock_get(EDITORIAL_POSTING_AUDITED, &audit_payload, &audit_len));
    CHECK_EQ_U64(test, answer_len, sizeof answer);
    CHECK_EQ_U64(test, audit_len, sizeof audit);
    memcpy(&answer, answer_payload, sizeof answer);
    memcpy(&audit, audit_payload, sizeof audit);
    CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_BROKEN);
    CHECK_EQ_U64(test, answer.reason, POSTING_REASON_UNAVAILABLE);
    CHECK_EQ_U64(test, answer.post_id[0], 0x10u);
    CHECK_EQ_U64(test, audit.reason, POSTING_REASON_UNAVAILABLE);
    posting_ask_audit_state_unchanged(test);
}

static void posting_ask_audit_direct_reads(ev_view_read *reads) {
    reads[0] = (ev_view_read){.state = posting_ask_bench_access(), .bytes = sizeof(posting_ask_access)};
    reads[1] = (ev_view_read){.state = posting_ask_bench_posts(), .bytes = sizeof(posts_state)};
    reads[2] = (ev_view_read){.state = posting_ask_bench_pubs(), .bytes = sizeof(publications_book)};
    reads[3] = (ev_view_read){.state = posting_ask_bench_drafting(), .bytes = sizeof(drafting_state)};
    reads[4] = (ev_view_read){.state = posting_ask_bench_rules(), .bytes = sizeof(rules_state)};
    reads[5] = (ev_view_read){.state = posting_ask_bench_content(), .bytes = sizeof(posting_content_state)};
    reads[6] = (ev_view_read){.state = posting_ask_bench_schedule(), .bytes = sizeof(schedule_state)};
    reads[7] = (ev_view_read){.state = posting_ask_bench_week_batch(), .bytes = sizeof(week_batch_state)};
    reads[8] = (ev_view_read){.state = posting_ask_bench_follow(), .bytes = sizeof(pub_follow_state)};
    reads[9] = (ev_view_read){.state = posting_ask_bench_marks(), .bytes = sizeof(pub_marks_state)};
    reads[10] = (ev_view_read){.state = posting_ask_bench_alerts(), .bytes = sizeof(posting_alerts_state)};
}

static void t_posting_ask_audit_direct_reader_mismatch_refused(ctest_t *test) {
    static const unsigned char tail[] = "{}";
    call_request request = posting_ask_audit_direct_req(POSTING_TOOL_WAITING, 5u);
    ev_view_read reads[11];
    ev_out out = posting_ask_audit_mock_out();
    ev_head head = {.kind = EDITORIAL_CALL_ASKED, .len = (uint32_t)sizeof request + 2u, .seq = 1u};
    ev_view view = {.read_count = 11u, .tail = tail, .tail_bytes = 2u, .slot_count = 0u,
                    .system = 1u, .base = EDITORIAL_SCOPE * EV_SCOPE_KINDS};
    const unsigned char *answer_payload = NULL;
    uint32_t answer_len = 0u;
    editorial_posting_answered answer;
    request.args_bytes = 3u;
    posting_ask_audit_open(test);
    posting_ask_audit_grant_editor(test, 5u, 2u);
    posting_ask_audit_snapshot();
    posting_ask_audit_direct_reads(reads);
    view.reads = reads;
    memcpy(posting_ask_audit_direct_payload, &request, sizeof request);
    memcpy(posting_ask_audit_direct_payload + sizeof request, tail, 2u);
    posting_ask_audit_mock_reset(true);
    posting_ask_module.handlers[0].handle(&view, &head, posting_ask_audit_direct_payload, &out);
    CHECK_EQ_U64(test, posting_ask_audit_mock_count, 2u);
    CHECK(test, posting_ask_audit_mock_get(EDITORIAL_POSTING_ANSWERED, &answer_payload, &answer_len));
    memcpy(&answer, answer_payload, sizeof answer);
    CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_INVALID);
    CHECK_EQ_U64(test, answer.reason, POSTING_REASON_BAD_ARGS);
    posting_ask_audit_state_unchanged(test);
}

static void t_posting_ask_audit_direct_invalid_ticket_silent(ctest_t *test) {
    call_request base = posting_ask_audit_direct_req(POSTING_TOOL_WAITING, 5u);
    call_request request;
    posting_ask_audit_open(test);
    posting_ask_audit_snapshot();
    request = base;
    request.ticket.tool = CALL_TOOL_MAX + 1u;
    CHECK_EQ_U64(test, posting_ask_audit_direct_call(&request, NULL, 0u), 0u);
    request = base;
    request.ticket.reserved = 1u;
    CHECK_EQ_U64(test, posting_ask_audit_direct_call(&request, NULL, 0u), 0u);
    request = base;
    request.ticket.caller = 0u;
    CHECK_EQ_U64(test, posting_ask_audit_direct_call(&request, NULL, 0u), 0u);
    request = base;
    request.ticket.caller = CALL_CALLER_LOGGED + 1u;
    CHECK_EQ_U64(test, posting_ask_audit_direct_call(&request, NULL, 0u), 0u);
    request = base;
    request.args_bytes = CALL_ARGS_MAX + 1u;
    CHECK_EQ_U64(test, posting_ask_audit_direct_call(&request, NULL, 0u), 0u);
    posting_ask_audit_state_unchanged(test);
}

static void t_posting_ask_audit_direct_invalid_address_silent(ctest_t *test) {
    call_request base = posting_ask_audit_direct_req(POSTING_TOOL_WAITING, 5u);
    call_request request;
    posting_ask_audit_open(test);
    posting_ask_audit_snapshot();
    request = base;
    request.address.system = 0u;
    CHECK_EQ_U64(test, posting_ask_audit_direct_call(&request, NULL, 0u), 0u);
    request = base;
    request.address.system = 2u;
    CHECK_EQ_U64(test, posting_ask_audit_direct_call(&request, NULL, 0u), 0u);
    request = base;
    request.address.system = CALL_SYSTEM_MAX + 1u;
    CHECK_EQ_U64(test, posting_ask_audit_direct_call(&request, NULL, 0u), 0u);
    request = base;
    request.address.slot = 0u;
    CHECK_EQ_U64(test, posting_ask_audit_direct_call(&request, NULL, 0u), 0u);
    request = base;
    request.address.slot = EDITORIAL_SCOPE + 1u;
    CHECK_EQ_U64(test, posting_ask_audit_direct_call(&request, NULL, 0u), 0u);
    posting_ask_audit_state_unchanged(test);
}

static void t_posting_ask_audit_direct_setup_tool_silent(ctest_t *test) {
    call_request request = posting_ask_audit_direct_req(EDITORIAL_SETUP_TOOL_FIRST, 5u);
    posting_ask_audit_open(test);
    posting_ask_audit_snapshot();
    for (uint16_t tool = EDITORIAL_SETUP_TOOL_FIRST; tool <= EDITORIAL_SETUP_TOOL_LAST; tool++) {
        request.ticket.tool = tool;
        CHECK_EQ_U64(test, posting_ask_audit_direct_call(&request, NULL, 0u), 0u);
    }
    posting_ask_audit_state_unchanged(test);
}

static void t_posting_ask_audit_direct_compose_tool_silent(ctest_t *test) {
    call_request request = posting_ask_audit_direct_req(22u, 5u);
    posting_ask_audit_open(test);
    posting_ask_audit_grant_editor(test, 5u, 2u);
    posting_ask_audit_snapshot();
    CHECK_EQ_U64(test, posting_ask_audit_direct_call(&request, NULL, 0u), 0u);
    request.ticket.caller = CALL_CALLER_LOGGED;
    CHECK_EQ_U64(test, posting_ask_audit_direct_call(&request, NULL, 0u), 0u);
    request.ticket.tool = 24u;
    CHECK(test, posting_ask_audit_direct_call(&request, NULL, 0u) > 0u);
}

static void t_posting_ask_audit_direct_null_view_silent(ctest_t *test) {
    call_request request = posting_ask_audit_direct_req(POSTING_TOOL_WAITING, 5u);
    ev_out out = posting_ask_audit_mock_out();
    ev_head head = {.kind = EDITORIAL_CALL_ASKED, .len = sizeof request, .seq = 1u};
    memcpy(posting_ask_audit_direct_payload, &request, sizeof request);
    posting_ask_audit_open(test);
    posting_ask_audit_snapshot();
    posting_ask_audit_mock_reset(false);
    posting_ask_module.handlers[0].handle(NULL, &head, posting_ask_audit_direct_payload, &out);
    CHECK_EQ_U64(test, posting_ask_audit_mock_count, 0u);
    posting_ask_audit_state_unchanged(test);
}

CTEST_SUITE("posting_ask_audit_direct",
            {"direct_unavailable_refused", t_posting_ask_audit_direct_unavailable_refused},
            {"direct_edit_unavailable_refused", t_posting_ask_audit_direct_edit_unavailable_refused},
            {"direct_reader_mismatch_refused", t_posting_ask_audit_direct_reader_mismatch_refused},
            {"direct_invalid_ticket_silent", t_posting_ask_audit_direct_invalid_ticket_silent},
            {"direct_invalid_address_silent", t_posting_ask_audit_direct_invalid_address_silent},
            {"direct_setup_tool_silent", t_posting_ask_audit_direct_setup_tool_silent},
            {"direct_compose_tool_silent", t_posting_ask_audit_direct_compose_tool_silent},
            {"direct_null_view_silent", t_posting_ask_audit_direct_null_view_silent})
