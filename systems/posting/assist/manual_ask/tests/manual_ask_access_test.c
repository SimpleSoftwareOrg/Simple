#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/manual_ask/tests/manual_ask_bench.h"

static manual_ask_bench bench;

static void manual_ask_access_t_empty_refuses_all(ctest_t *test) {
    manual_ask_bench_call call = {.tool = 8u, .caller = CALL_CALLER_PERSON, .person = MANUAL_ASK_BENCH_OWNER,
                                  .args = "{}"};
    assist_manual_audited audit;
    CHECK(test, manual_ask_bench_open(&bench));
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, bench.has_reply, 1u);
    CHECK_EQ_U64(test, bench.reply_error, 1u);
    CHECK_EQ_STR(test, bench.reply_text, "not_allowed");
    CHECK(test, manual_ask_bench_audit(&bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, 2u);
    CHECK_EQ_U64(test, audit.reason, 1u);
}

static void manual_ask_access_t_non_person_callers_refused(ctest_t *test) {
    manual_ask_bench_call call = {.tool = 8u, .caller = CALL_CALLER_READER, .person = MANUAL_ASK_BENCH_OWNER,
                                  .args = "{}"};
    CHECK(test, manual_ask_bench_open(&bench));
    manual_ask_bench_seed_owner(MANUAL_ASK_BENCH_OWNER, "owner@example.org");
    manual_ask_bench_seed_editor(MANUAL_ASK_BENCH_EDITOR, 2u);
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, bench.reply_error, 1u);
    CHECK_EQ_STR(test, bench.reply_text, "not_allowed");
    call.caller = CALL_CALLER_LOGGED;
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, bench.reply_error, 1u);
    CHECK_EQ_STR(test, bench.reply_text, "not_allowed");
    call.caller = CALL_CALLER_PERSON;
    call.person = 0u;
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, bench.reply_error, 1u);
    CHECK_EQ_STR(test, bench.reply_text, "not_allowed");
}

static void manual_ask_access_t_owner_editor_approver_allowed(ctest_t *test) {
    manual_ask_bench_call call = {.tool = 8u, .caller = CALL_CALLER_PERSON, .args = "{}"};
    CHECK(test, manual_ask_bench_open(&bench));
    manual_ask_bench_seed_owner(MANUAL_ASK_BENCH_OWNER, "owner@example.org");
    manual_ask_bench_seed_editor(MANUAL_ASK_BENCH_EDITOR, 2u);
    manual_ask_bench_seed_approver(MANUAL_ASK_BENCH_APPROVER, 1u);
    call.person = MANUAL_ASK_BENCH_OWNER;
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, bench.reply_error, 0u);
    call.person = MANUAL_ASK_BENCH_EDITOR;
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, bench.reply_error, 0u);
    call.person = MANUAL_ASK_BENCH_APPROVER;
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, bench.reply_error, 0u);
    call.person = MANUAL_ASK_BENCH_NOBODY;
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, bench.reply_error, 1u);
    CHECK_EQ_STR(test, bench.reply_text, "not_allowed");
}

static void manual_ask_access_t_reader_read_only(ctest_t *test) {
    manual_ask_bench_call call = {.tool = 8u, .caller = CALL_CALLER_PERSON, .person = MANUAL_ASK_BENCH_READER,
                                  .args = "{}"};
    CHECK(test, manual_ask_bench_open(&bench));
    manual_ask_bench_seed_editor(MANUAL_ASK_BENCH_READER, 1u);
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, bench.reply_error, 0u);
    call.tool = 10u;
    call.args = "{\"pub_id\":\"01010101010101010101010101010101\",\"url\":\"https://site.example/p/1\"}";
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, bench.reply_error, 1u);
    CHECK_EQ_STR(test, bench.reply_text, "not_allowed");
    call.tool = 11u;
    call.args = "{\"pub_id\":\"01010101010101010101010101010101\",\"close_reason\":2}";
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, bench.reply_error, 1u);
    CHECK_EQ_STR(test, bench.reply_text, "not_allowed");
}

static void manual_ask_access_t_passes_over_other_tools(ctest_t *test) {
    manual_ask_bench_call call = {.tool = 0u, .caller = CALL_CALLER_PERSON, .person = MANUAL_ASK_BENCH_OWNER,
                                  .args = "{}"};
    CHECK(test, manual_ask_bench_open(&bench));
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, bench.has_reply, 0u);
    call.tool = 7u;
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, bench.has_reply, 0u);
    call.tool = 12u;
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, bench.has_reply, 0u);
}

static void manual_ask_access_t_state_size_and_limits_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(manual_ask_state), 4256);
    CHECK_EQ_U64(test, MANUAL_ASK_EDITORS_CAP, 128);
    CHECK_EQ_U64(test, MANUAL_ASK_APPROVERS_CAP, 64);
    CHECK_EQ_U64(test, MANUAL_ASK_AUDIT_CAP, 64);
    CHECK_EQ_U64(test, MANUAL_ASK_LIST_LIMIT_MAX, 16);
    CHECK_EQ_U64(test, MANUAL_ASK_TOOL_BASE, 8);
    CHECK_EQ_U64(test, MANUAL_ASK_TOOL_COUNT, 4);
}

CTEST_SUITE("manual_ask_access",
            {"empty_refuses_all", manual_ask_access_t_empty_refuses_all},
            {"non_person_callers_refused", manual_ask_access_t_non_person_callers_refused},
            {"owner_editor_approver_allowed", manual_ask_access_t_owner_editor_approver_allowed},
            {"reader_read_only", manual_ask_access_t_reader_read_only},
            {"passes_over_other_tools", manual_ask_access_t_passes_over_other_tools},
            {"state_size_and_limits_pinned", manual_ask_access_t_state_size_and_limits_pinned})
