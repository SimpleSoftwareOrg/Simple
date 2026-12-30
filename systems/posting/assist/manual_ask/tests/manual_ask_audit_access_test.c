#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "manual_ask_audit_helpers.h"

static manual_ask_bench manual_ask_audit_access_bench;
static const manual_ask_audit_expect manual_ask_audit_access_not_allowed = {
    .reply = "not_allowed", .outcome = ASSIST_AUDIT_REFUSED, .reason = MANUAL_ASK_REASON_NOT_ALLOWED
};

static manual_ask_bench_call manual_ask_audit_access_call(uint16_t tool, uint8_t caller, uint32_t person,
                                                          const char *args) {
    manual_ask_bench_call call = {.tool = tool, .caller = caller, .person = person, .conn = 7u,
                                  .args = args};
    return call;
}

static void manual_ask_audit_access_expect_raw_refusal(ctest_t *test, const call_request *req,
                                                       int64_t now_utc, const manual_ask_audit_expect *spec) {
    core_str_t tail = {.ptr = "{}", .len = 2u};
    assist_manual_audited audit = {0};
    manual_ask_audit_mark_state();
    CHECK_EQ_I64(test, manual_ask_bench_ask_raw(&manual_ask_audit_access_bench, req, tail, now_utc), EVTEST_OK);
    CHECK_EQ_U64(test, manual_ask_audit_access_bench.reply_error, 1u);
    CHECK_EQ_STR(test, manual_ask_audit_access_bench.reply_text, spec->reply);
    CHECK_EQ_U64(test, manual_ask_audit_output_total(&manual_ask_audit_access_bench), 2u);
    CHECK_EQ_U64(test, manual_ask_bench_count(&manual_ask_audit_access_bench, ASSIST_MANUAL_AUDITED), 1u);
    CHECK_EQ_U64(test, manual_ask_bench_count(&manual_ask_audit_access_bench, ASSIST_CALL_REPLY), 1u);
    CHECK(test, manual_ask_bench_audit(&manual_ask_audit_access_bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, spec->outcome);
    CHECK_EQ_U64(test, audit.reason, spec->reason);
    CHECK_EQ_U64(test, audit.action, (uint64_t)(req->ticket.tool - MANUAL_ASK_TOOL_BASE));
    CHECK(test, manual_ask_bench_records_valid(&manual_ask_audit_access_bench));
    CHECK(test, manual_ask_audit_state_same());
}

static call_request manual_ask_audit_access_request(uint16_t tool) {
    return (call_request){.ticket = {.conn = 7u, .person = MANUAL_ASK_BENCH_EDITOR, .tool = tool,
                                     .caller = CALL_CALLER_PERSON},
                          .starts = 100u, .address = {.system = 7u, .slot = ASSIST_SCOPE},
                          .args_bytes = 2u};
}

static void t_manual_ask_audit_not_allowed_empty_access_lists(ctest_t *test) {
    uint16_t tool;
    CHECK(test, manual_ask_bench_open(&manual_ask_audit_access_bench));
    for (tool = MANUAL_ASK_TOOL_BASE; tool < MANUAL_ASK_TOOL_BASE + MANUAL_ASK_TOOL_COUNT; tool++) {
        manual_ask_bench_call call = manual_ask_audit_access_call(tool, CALL_CALLER_PERSON,
                                                                  MANUAL_ASK_BENCH_NOBODY, "{}");
        manual_ask_audit_helpers_check_refusal(test, &manual_ask_audit_access_bench, &call,
                                               &manual_ask_audit_access_not_allowed);
    }
}

static void t_manual_ask_audit_not_allowed_unseeded_owners(ctest_t *test) {
    manual_ask_bench_call call = manual_ask_audit_access_call(8u, CALL_CALLER_PERSON,
                                                              MANUAL_ASK_BENCH_OWNER, "{}");
    CHECK(test, manual_ask_bench_open(&manual_ask_audit_access_bench));
    CHECK(test, manual_ask_audit_seed_person_only(MANUAL_ASK_BENCH_OWNER, "owner@venue-example.test"));
    manual_ask_audit_helpers_check_refusal(test, &manual_ask_audit_access_bench, &call,
                                           &manual_ask_audit_access_not_allowed);
}

static void t_manual_ask_audit_not_allowed_logged_caller(ctest_t *test) {
    manual_ask_bench_call call = manual_ask_audit_access_call(8u, CALL_CALLER_LOGGED,
                                                              MANUAL_ASK_BENCH_EDITOR, "{}");
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_access_bench));
    manual_ask_audit_helpers_check_refusal(test, &manual_ask_audit_access_bench, &call,
                                           &manual_ask_audit_access_not_allowed);
}

static void t_manual_ask_audit_not_allowed_reader_caller(ctest_t *test) {
    manual_ask_bench_call call = manual_ask_audit_access_call(8u, CALL_CALLER_READER,
                                                              MANUAL_ASK_BENCH_EDITOR, "{}");
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_access_bench));
    manual_ask_audit_helpers_check_refusal(test, &manual_ask_audit_access_bench, &call,
                                           &manual_ask_audit_access_not_allowed);
}

static void t_manual_ask_audit_not_allowed_person_zero(ctest_t *test) {
    manual_ask_bench_call call = manual_ask_audit_access_call(8u, CALL_CALLER_PERSON, 0u, "{}");
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_access_bench));
    manual_ask_audit_helpers_check_refusal(test, &manual_ask_audit_access_bench, &call,
                                           &manual_ask_audit_access_not_allowed);
}

static void t_manual_ask_audit_not_allowed_reader_posted(ctest_t *test) {
    manual_ask_bench_call call = manual_ask_audit_access_call(10u, CALL_CALLER_PERSON,
                                                              MANUAL_ASK_BENCH_READER, "{}");
    CHECK(test, manual_ask_audit_open_reader(&manual_ask_audit_access_bench));
    manual_ask_audit_helpers_check_refusal(test, &manual_ask_audit_access_bench, &call,
                                           &manual_ask_audit_access_not_allowed);
}

static void t_manual_ask_audit_not_allowed_reader_skip(ctest_t *test) {
    manual_ask_bench_call call = manual_ask_audit_access_call(11u, CALL_CALLER_PERSON,
                                                              MANUAL_ASK_BENCH_READER, "{}");
    CHECK(test, manual_ask_audit_open_reader(&manual_ask_audit_access_bench));
    manual_ask_audit_helpers_check_refusal(test, &manual_ask_audit_access_bench, &call,
                                           &manual_ask_audit_access_not_allowed);
}

static void t_manual_ask_audit_not_allowed_disabled_approver(ctest_t *test) {
    manual_ask_bench_call call = manual_ask_audit_access_call(8u, CALL_CALLER_PERSON,
                                                              MANUAL_ASK_BENCH_APPROVER, "{}");
    CHECK(test, manual_ask_bench_open(&manual_ask_audit_access_bench));
    manual_ask_bench_seed_approver(MANUAL_ASK_BENCH_APPROVER, 1u);
    manual_ask_bench_seed_approver(MANUAL_ASK_BENCH_APPROVER, 0u);
    manual_ask_audit_helpers_check_refusal(test, &manual_ask_audit_access_bench, &call,
                                           &manual_ask_audit_access_not_allowed);
}

static void t_manual_ask_audit_ticket_tool_160_dropped(ctest_t *test) {
    call_request req = manual_ask_audit_access_request(160u);
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_access_bench));
    manual_ask_audit_helpers_check_drop(test, &manual_ask_audit_access_bench, &req);
}

static void t_manual_ask_audit_ticket_caller_0_dropped(ctest_t *test) {
    call_request req = manual_ask_audit_access_request(8u);
    req.ticket.caller = 0u;
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_access_bench));
    manual_ask_audit_helpers_check_drop(test, &manual_ask_audit_access_bench, &req);
}

static void t_manual_ask_audit_ticket_caller_4_dropped(ctest_t *test) {
    call_request req = manual_ask_audit_access_request(8u);
    req.ticket.caller = 4u;
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_access_bench));
    manual_ask_audit_helpers_check_drop(test, &manual_ask_audit_access_bench, &req);
}

static void t_manual_ask_audit_ticket_caller_5_dropped(ctest_t *test) {
    call_request req = manual_ask_audit_access_request(8u);
    req.ticket.caller = 5u;
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_access_bench));
    manual_ask_audit_helpers_check_drop(test, &manual_ask_audit_access_bench, &req);
}

static void t_manual_ask_audit_address_system_0_dropped(ctest_t *test) {
    call_request req = manual_ask_audit_access_request(8u);
    req.address.system = 0u;
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_access_bench));
    manual_ask_audit_helpers_check_drop(test, &manual_ask_audit_access_bench, &req);
}

static void t_manual_ask_audit_address_system_17_dropped(ctest_t *test) {
    call_request req = manual_ask_audit_access_request(8u);
    req.address.system = 17u;
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_access_bench));
    manual_ask_audit_helpers_check_drop(test, &manual_ask_audit_access_bench, &req);
}

static void t_manual_ask_audit_address_system_other_dropped(ctest_t *test) {
    call_request req = manual_ask_audit_access_request(8u);
    req.address.system = 1u;
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_access_bench));
    manual_ask_audit_helpers_check_drop(test, &manual_ask_audit_access_bench, &req);
}

static void t_manual_ask_audit_address_slot_other_dropped(ctest_t *test) {
    call_request req = manual_ask_audit_access_request(8u);
    req.address.slot = ASSIST_SCOPE + 1u;
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_access_bench));
    manual_ask_audit_helpers_check_drop(test, &manual_ask_audit_access_bench, &req);
}

static void t_manual_ask_audit_tool_7_passed_over(ctest_t *test) {
    call_request req = manual_ask_audit_access_request(7u);
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_access_bench));
    manual_ask_audit_helpers_check_drop(test, &manual_ask_audit_access_bench, &req);
}

static void t_manual_ask_audit_tool_12_passed_over(ctest_t *test) {
    call_request req = manual_ask_audit_access_request(12u);
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_access_bench));
    manual_ask_audit_helpers_check_drop(test, &manual_ask_audit_access_bench, &req);
}

static void t_manual_ask_audit_unavailable_now_zero(ctest_t *test) {
    static const manual_ask_audit_expect expect = {
        .reply = "unavailable", .outcome = ASSIST_AUDIT_REFUSED, .reason = MANUAL_ASK_REASON_UNAVAILABLE
    };
    call_request req = manual_ask_audit_access_request(8u);
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_access_bench));
    manual_ask_audit_access_expect_raw_refusal(test, &req, 0, &expect);
}

static void t_manual_ask_audit_unavailable_now_negative(ctest_t *test) {
    static const manual_ask_audit_expect expect = {
        .reply = "unavailable", .outcome = ASSIST_AUDIT_REFUSED, .reason = MANUAL_ASK_REASON_UNAVAILABLE
    };
    call_request req = manual_ask_audit_access_request(8u);
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_access_bench));
    manual_ask_audit_access_expect_raw_refusal(test, &req, -1, &expect);
}

CTEST_SUITE("manual_ask_audit_access",
            {"not_allowed_empty_access_lists", t_manual_ask_audit_not_allowed_empty_access_lists},
            {"not_allowed_unseeded_owners", t_manual_ask_audit_not_allowed_unseeded_owners},
            {"not_allowed_logged_caller", t_manual_ask_audit_not_allowed_logged_caller},
            {"not_allowed_reader_caller", t_manual_ask_audit_not_allowed_reader_caller},
            {"not_allowed_person_zero", t_manual_ask_audit_not_allowed_person_zero},
            {"not_allowed_reader_posted", t_manual_ask_audit_not_allowed_reader_posted},
            {"not_allowed_reader_skip", t_manual_ask_audit_not_allowed_reader_skip},
            {"not_allowed_disabled_approver", t_manual_ask_audit_not_allowed_disabled_approver},
            {"ticket_tool_160_dropped", t_manual_ask_audit_ticket_tool_160_dropped},
            {"ticket_caller_0_dropped", t_manual_ask_audit_ticket_caller_0_dropped},
            {"ticket_caller_4_dropped", t_manual_ask_audit_ticket_caller_4_dropped},
            {"ticket_caller_5_dropped", t_manual_ask_audit_ticket_caller_5_dropped},
            {"address_system_0_dropped", t_manual_ask_audit_address_system_0_dropped},
            {"address_system_17_dropped", t_manual_ask_audit_address_system_17_dropped},
            {"address_system_other_dropped", t_manual_ask_audit_address_system_other_dropped},
            {"address_slot_other_dropped", t_manual_ask_audit_address_slot_other_dropped},
            {"tool_7_passed_over", t_manual_ask_audit_tool_7_passed_over},
            {"tool_12_passed_over", t_manual_ask_audit_tool_12_passed_over},
            {"unavailable_now_zero", t_manual_ask_audit_unavailable_now_zero},
            {"unavailable_now_negative", t_manual_ask_audit_unavailable_now_negative})
