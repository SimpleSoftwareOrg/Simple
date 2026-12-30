#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_words/run_words.h"

enum { ROOM_BYTES = 256 };

static char room[ROOM_BYTES];
static core_buf_t into;

static core_buf_t *fresh(void) {
    (void)core_buf_init(&into, room, sizeof room);
    return &into;
}

static void t_missing_rules_name_the_two_files(ctest_t *test) {
    run_words_reason(fresh(), RUN_STAGE_BRIEF, RUN_BRIEF_WHY_RULES);
    CHECK_EQ_STR(test, core_buf_cstr(&into),
                 "the rules cannot be read: AGENTS.md or .github/factory/brief.md is missing at the run's commit, "
                 "brief.md is empty there, or both are too long together");
}

static void t_a_bad_issue_names_the_comments(ctest_t *test) {
    run_words_reason(fresh(), RUN_STAGE_BRIEF, RUN_BRIEF_WHY_ISSUE);
    CHECK_EQ_STR(test, core_buf_cstr(&into), "the issue cannot be read, is too long, or has more comments than a run reads");
}

static void t_a_stage_has_its_own_reasons(ctest_t *test) {
    run_words_reason(fresh(), RUN_STAGE_CLONE, RUN_CLONE_WHY_STOPPED);
    CHECK_EQ_STR(test, core_buf_cstr(&into), "it was stopped");
    run_words_reason(fresh(), RUN_STAGE_CLONE, RUN_CLONE_WHY_STORE);
    CHECK_EQ_STR(test, core_buf_cstr(&into),
                 "the patch of the earlier run is no longer stored as it was, start the issue again");
    run_words_reason(fresh(), RUN_STAGE_CLONE, RUN_CLONE_WHY_CONTENT);
    CHECK_EQ_STR(test, core_buf_cstr(&into),
                 "the patch of the earlier run breaks a rule of today, start the issue again");
    run_words_reason(fresh(), RUN_STAGE_CLONE, RUN_CLONE_WHY_DIFFERENT);
    CHECK_EQ_STR(test, core_buf_cstr(&into),
                 "the earlier patch did not come out the same, start the issue again");
    run_words_reason(fresh(), RUN_STAGE_CLONE, RUN_CLONE_WHY_PIECES);
    CHECK_EQ_STR(test, core_buf_cstr(&into),
                 "the comparison with the earlier patch was cut short, try again");
    run_words_reason(fresh(), RUN_STAGE_CLONE, RUN_WHY_EXIT);
    CHECK_EQ_STR(test, core_buf_cstr(&into), "a program failed");
    run_words_reason(fresh(), RUN_STAGE_BRIEF, RUN_BRIEF_WHY_OUTSIDER);
    CHECK_EQ_STR(test, core_buf_cstr(&into), "the issue was written by someone outside the repository, or written or changed by someone not among its people");
    run_words_reason(fresh(), RUN_STAGE_BRIEF, RUN_BRIEF_WHY_PULL);
    CHECK_EQ_STR(test, core_buf_cstr(&into), "the number belongs to a pull request, not to an issue");
    run_words_reason(fresh(), RUN_STAGE_BRIEF, RUN_BRIEF_WHY_SECRET);
    CHECK_EQ_STR(test, core_buf_cstr(&into), "a key or a login token is in the note or in the issue; it is recorded here now, so replace it");
    run_words_reason(fresh(), RUN_STAGE_BRIEF, RUN_BRIEF_WHY_UNCHECKED);
    CHECK_EQ_STR(test, core_buf_cstr(&into), "the brief could not be checked for keys and login tokens, try again");
    run_words_reason(fresh(), UINT8_MAX, UINT8_MAX);
    CHECK_EQ_STR(test, core_buf_cstr(&into), "an unknown reason");
}

static void t_a_verdict_has_words(ctest_t *test) {
    run_words_verdict(fresh(), RUN_PATCH_LINK);
    CHECK_EQ_STR(test, core_buf_cstr(&into), "the patch has a symbolic link");
    run_words_verdict(fresh(), UINT8_MAX);
    CHECK_EQ_STR(test, core_buf_cstr(&into), "an unknown reason");
}

static void t_the_agent_is_named_with_its_cause(ctest_t *test) {
    run_words_agent(fresh(), 0, 0);
    CHECK_EQ_STR(test, core_buf_cstr(&into), "");
    run_words_agent(fresh(), RUN_AGENT_TIMEOUT, RUN_AGENT_CAUSE_WALL);
    CHECK_EQ_STR(test, core_buf_cstr(&into), ", the agent ran out of time (the time limit)");
    run_words_agent(fresh(), RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_NO_ANSWER);
    CHECK_EQ_STR(test, core_buf_cstr(&into), ", the agent crashed (no answer from the service, the login is not to blame)");
}

static void t_a_count_has_words_around_it(ctest_t *test) {
    run_words_count(fresh(), "+", UINT64_MAX, " lines");
    CHECK_EQ_STR(test, core_buf_cstr(&into), "+18446744073709551615 lines");
}

static bool amount_is(uint64_t amount, const char *want) {
    run_words_amount(fresh(), amount);
    return strcmp(core_buf_cstr(&into), want) == 0;
}

static void t_a_large_amount_is_rounded(ctest_t *test) {
    CHECK(test, amount_is(0, "0") && amount_is(9999, "9999") && amount_is(10000, "10 k"));
    CHECK(test, amount_is(45678, "46 k") && amount_is(999499, "999 k"));
}

static void t_a_million_has_one_decimal(ctest_t *test) {
    CHECK(test, amount_is(999500, "1.0 M") && amount_is(UINT64_MAX, "18446744073709.6 M"));
    CHECK(test, amount_is(8258973, "8.3 M") && amount_is(9949999, "9.9 M") && amount_is(9950000, "10.0 M"));
}

static bool span_is(uint64_t seconds, const char *want) {
    run_words_span(fresh(), seconds);
    return strcmp(core_buf_cstr(&into), want) == 0;
}

static void t_a_span_has_minutes_and_hours(ctest_t *test) {
    CHECK(test, span_is(0, "0 s") && span_is(59, "59 s") && span_is(60, "1 min 0 s"));
    CHECK(test, span_is(568, "9 min 28 s") && span_is(3599, "59 min 59 s"));
    CHECK(test, span_is(3600, "1 h 0 min") && span_is(3725, "1 h 2 min") && span_is(90000, "25 h 0 min"));
}

CTEST_SUITE("reason_words", {"missing_rules_name_the_two_files", t_missing_rules_name_the_two_files},
            {"a_bad_issue_names_the_comments", t_a_bad_issue_names_the_comments},
            {"a_stage_has_its_own_reasons", t_a_stage_has_its_own_reasons}, {"a_verdict_has_words", t_a_verdict_has_words},
            {"the_agent_is_named_with_its_cause", t_the_agent_is_named_with_its_cause}, {"a_count_has_words_around_it", t_a_count_has_words_around_it},
            {"a_large_amount_is_rounded", t_a_large_amount_is_rounded},
            {"a_million_has_one_decimal", t_a_million_has_one_decimal}, {"a_span_has_minutes_and_hours", t_a_span_has_minutes_and_hours})
