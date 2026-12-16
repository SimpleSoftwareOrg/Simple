#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"
#include "systems/house/cases/cases_ask/tests/cases_ask_bench.h"
#include "systems/house/cases/cases_keep/tests/cases_keep_kit.h"
#include "systems/house/shared/house_access/house_access.h"

enum { LONG_TEXT = 16000, WANTED_ROOM = 1024 };

static const char fight[] = "{\"title\":\"Fight at the door\",\"place\":\"outside\"}";
static const char open_line[] =
    "The case files are open: cases, profiles, roles, entries, actions, outcomes and bans. Cases are kept indefinitely.\n";
static const char file_lines[] =
    "Profiles: 0 of 512.\nProfile roles: 0 of 1024.\nLinks between cases: 0 of 256.\nProfile text bytes: 0 of 65536.\n"
    "Entries: 0 of 1024.\nEntry text bytes: 0 of 131072.\nActions: 0 of 512.\nOutcomes: 0 of 256.\n"
    "Action and outcome text bytes: 0 of 32768.\n";
static const char cases_warning[] =
    "Warning: the cases are 80% full or more; when full, new ones are refused and the old ones stay.\n";
static cases_keep_state state;
static char long_text[LONG_TEXT + 1];
static char wanted[WANTED_ROOM];

static void open_cases(uint32_t count) {
    memset(&state, 0, sizeof state);
    cases_kit_at(ask_bench_time_us);
    for (uint32_t index = 1; index <= count; index++) cases_kit_open(&state, index, index == 1u ? "First case" : "Case", "");
}

static bool reply_holds(const char *part) {
    bool is_error = true;
    const char *reply = ask_bench_reply(&is_error);
    return reply != NULL && strstr(reply, part) != NULL;
}

static bool first_case_reads(void) {
    bool is_error = true;
    if (ask_bench_ask_as(CASES_TOOL_GET, ASK_BENCH_OWNER, "{\"case\":1}") != EVTEST_OK) return false;
    return reply_holds("Case 1 (2026-002): First case\n") && ask_bench_reply(&is_error) != NULL && !is_error;
}

static void t_a_full_book_refuses_a_new_case_and_keeps_every_old_one(ctest_t *test) {
    open_cases(CASES_KEEP_CASES);
    CHECK_EQ_U64(test, cases_keep_count(&state.book), 1024);
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_preset(&state));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_OPEN, ASK_BENCH_OWNER, fight,
                                     "Refused: the case book holds 1024 cases, the most it can; nothing was changed.\n"));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_CREATE, CASES_SEEN_INVALID, 0, 0));
    CHECK(test, ask_bench_fold_outputs() == EVTEST_OK);
    CHECK_EQ_U64(test, cases_keep_count(ask_bench_book()), 1024);
    CHECK(test, cases_keep_find(ask_bench_book(), 1) != NULL && cases_keep_find(ask_bench_book(), 1024) != NULL);
    CHECK(test, first_case_reads());
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_GET, CASES_SEEN_ALLOWED, 1, 1));
}

static bool owner_status_is(uint32_t cases, uint32_t text_bytes, const char *warning) {
    if (!ask_bench_reset() || !ask_bench_preset(&state)) return false;
    snprintf(wanted, sizeof wanted, "%sCases: %u of 1024.\n%sGrants: 0 of 512.\nCase text bytes: %u of 262144.\n%s", open_line,
             (unsigned)cases, warning, (unsigned)text_bytes, file_lines);
    if (!ask_bench_answer_is(CASES_TOOL_STATUS, ASK_BENCH_OWNER, "{}", wanted)) return false;
    return ask_bench_seen_is(HOUSE_CASE_LIST, CASES_SEEN_ALLOWED, 0, 0);
}

static void t_the_status_warns_at_820_cases_and_not_at_819(ctest_t *test) {
    open_cases(819);
    CHECK(test, owner_status_is(819, 3282, ""));
    cases_kit_open(&state, 820, "Case", "");
    CHECK(test, owner_status_is(820, 3286, cases_warning));
}

static void t_staff_see_only_how_many_cases_they_may_see(ctest_t *test) {
    open_cases(900);
    cases_kit_grant(&state, 5, ASK_BENCH_STAFF, CASES_LEVEL_VIEW);
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_preset(&state));
    snprintf(wanted, sizeof wanted, "%sCases you may see: 1.\n", open_line);
    CHECK(test, ask_bench_answer_is(CASES_TOOL_STATUS, ASK_BENCH_STAFF, "{}", wanted));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_LIST, CASES_SEEN_ALLOWED, 0, 0));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_STATUS, ASK_BENCH_OWNER, "{\"x\":1}", "unknown argument: x.\n"));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_LIST, CASES_SEEN_INVALID, 0, 0));
}

static void t_every_table_warns_from_80_percent(ctest_t *test) {
    CHECK(test, !cases_words_nearly_full(819, CASES_KEEP_CASES));
    CHECK(test, cases_words_nearly_full(820, CASES_KEEP_CASES));
    CHECK(test, !cases_words_nearly_full(409, CASES_KEEP_GRANTS));
    CHECK(test, cases_words_nearly_full(410, CASES_KEEP_GRANTS));
    CHECK(test, !cases_words_nearly_full(209715, CASES_KEEP_POOL_BYTES));
    CHECK(test, cases_words_nearly_full(209716, CASES_KEEP_POOL_BYTES));
}

static void t_a_full_grant_book_refuses_and_keeps_the_old_grants(ctest_t *test) {
    open_cases(33);
    for (uint32_t index = 0; index < CASES_KEEP_GRANTS; index++) cases_kit_grant(&state, 1 + index / 16, 100 + index % 16, 1);
    CHECK_EQ_U64(test, cases_keep_grant_count(&state.book), 512);
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_preset(&state));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_GRANT, ASK_BENCH_OWNER, "{\"case\":33,\"person\":2,\"level\":\"view\"}",
                                     "Refused: the case book holds 512 grants, the most it can; revoke one first; nothing was "
                                     "changed.\n"));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_GRANT, CASES_SEEN_INVALID, 33, 0));
    CHECK(test, ask_bench_fold_outputs() == EVTEST_OK);
    CHECK_EQ_U64(test, cases_keep_grant_count(ask_bench_book()), 512);
    CHECK(test, cases_keep_grant_of(ask_bench_book(), 1, 100) != NULL && cases_keep_grant_of(ask_bench_book(), 32, 115) != NULL);
}

static void t_full_case_texts_refuse_a_new_case_and_keep_the_old_texts(ctest_t *test) {
    memset(long_text, 'd', LONG_TEXT);
    open_cases(1);
    for (uint32_t index = 2; index <= 17; index++) cases_kit_open(&state, index, "T", long_text);
    long_text[262144 - 10 - 16 * 16001 - 1] = 0;
    cases_kit_open(&state, 18, "T", long_text);
    CHECK_EQ_U64(test, state.text.used, 262144);
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_preset(&state));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_OPEN, ASK_BENCH_OWNER, fight,
                                     "Refused: the case texts are full; write a shorter description; nothing was changed.\n"));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_CREATE, CASES_SEEN_INVALID, 0, 0));
    CHECK(test, ask_bench_fold_outputs() == EVTEST_OK);
    CHECK_EQ_U64(test, ask_bench_text()->used, 262144);
    CHECK(test, first_case_reads());
}

CTEST_SUITE("cases_ask_full",
            {"a_full_book_refuses_a_new_case_and_keeps_every_old_one", t_a_full_book_refuses_a_new_case_and_keeps_every_old_one},
            {"the_status_warns_at_820_cases_and_not_at_819", t_the_status_warns_at_820_cases_and_not_at_819},
            {"staff_see_only_how_many_cases_they_may_see", t_staff_see_only_how_many_cases_they_may_see},
            {"every_table_warns_from_80_percent", t_every_table_warns_from_80_percent},
            {"a_full_grant_book_refuses_and_keeps_the_old_grants", t_a_full_grant_book_refuses_and_keeps_the_old_grants},
            {"full_case_texts_refuse_a_new_case_and_keep_the_old_texts",
             t_full_case_texts_refuse_a_new_case_and_keep_the_old_texts})
