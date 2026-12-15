#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_ask/tests/cases_ask_bench.h"
#include "systems/house/cases/cases_file/tests/cases_file_kit.h"
#include "systems/house/cases/cases_keep/tests/cases_keep_kit.h"
#include "systems/house/shared/house_access/house_access.h"

enum { ARGS_ROOM = 1024 };

typedef struct correction {
    const char *first;
    const char *second;
    const char *shown;
} correction;

static const char by_series[] = ",\"outcome\":\"banned\",\"day\":\"2026-12-01\",\"from\":\"2026-12-05\",\"until\":\"2026-12-20\","
                                "\"scope\":\"series\",\"series\":\"00112233445566778899aabbccddeeff\",\"authority\":\"Door team\",\"reference\":\"Note 4\"";
static const char by_all[] = ",\"outcome\":\"banned\",\"day\":\"2026-12-01\",\"from\":\"2026-12-05\",\"until\":\"2026-12-20\"";
static const char warned[] = ",\"outcome\":\"warned\",\"day\":\"2026-12-01\",\"authority\":\"Door team\",\"reference\":\"Note 4\"";

static const correction kept[] = {
    {by_series, ",\"outcome\":\"banned\"",
     "banned from the night of 2026-12-05 to the night of 2026-12-20, both included, the series "
     "00112233445566778899aabbccddeeff (Door team, Note 4); decided on 2026-12-01."},
    {by_series, ",\"outcome\":\"banned\",\"until\":\"2027-01-10\"",
     "banned from the night of 2026-12-05 to the night of 2027-01-10, both included, the series "
     "00112233445566778899aabbccddeeff (Door team, Note 4); decided on 2026-12-01."},
    {by_series, ",\"outcome\":\"banned\",\"from\":\"2026-12-12\"",
     "banned from the night of 2026-12-12 to the night of 2026-12-20, both included, the series "
     "00112233445566778899aabbccddeeff (Door team, Note 4); decided on 2026-12-01."},
    {by_series, ",\"outcome\":\"banned\",\"day\":\"2026-12-03\",\"scope\":\"series\"",
     "banned from the night of 2026-12-05 to the night of 2026-12-20, both included, the series "
     "00112233445566778899aabbccddeeff (Door team, Note 4); decided on 2026-12-03."},
    {by_series, ",\"outcome\":\"banned\",\"series\":\"ffeeddccbbaa99887766554433221100\"",
     "banned from the night of 2026-12-05 to the night of 2026-12-20, both included, the series "
     "ffeeddccbbaa99887766554433221100 (Door team, Note 4); decided on 2026-12-01."},
    {by_series, ",\"outcome\":\"banned\",\"scope\":\"all\"",
     "banned from the night of 2026-12-05 to the night of 2026-12-20, both included, every event (Door team, Note 4); "
     "decided on 2026-12-01."},
    {by_all, ",\"outcome\":\"banned\",\"reference\":\"Note 7\"",
     "banned from the night of 2026-12-05 to the night of 2026-12-20, both included, every event (Note 7); decided on 2026-12-01."},
    {by_all, ",\"outcome\":\"banned\",\"scope\":\"series\",\"series\":\"ffeeddccbbaa99887766554433221100\"",
     "banned from the night of 2026-12-05 to the night of 2026-12-20, both included, the series "
     "ffeeddccbbaa99887766554433221100; decided on 2026-12-01."},
    {warned, ",\"outcome\":\"warned\",\"reference\":\"Note 5\"", "warned (Door team, Note 5); decided on 2026-12-01."},
};

static const correction changed[] = {
    {by_series, ",\"outcome\":\"warned\"", "warned (Door team, Note 4); decided on 2026-12-11."},
    {warned, ",\"outcome\":\"banned\",\"from\":\"2026-12-11\",\"until\":\"2026-12-12\"",
     "banned from the night of 2026-12-11 to the night of 2026-12-12, both included, every event (Door team, Note 4); "
     "decided on 2026-12-11."},
    {warned, ",\"outcome\":\"talked\",\"authority\":\"\",\"reference\":\"\"", "talked to; decided on 2026-12-11."},
};

static const correction refused[] = {
    {warned, ",\"outcome\":\"banned\"", "a ban needs from and until, its first and last night"},
    {warned, ",\"outcome\":\"banned\",\"from\":\"2026-12-12\"", "a ban needs from and until, its first and last night"},
    {by_series, ",\"outcome\":\"banned\",\"until\":\"2026-12-04\"", "until must be on or after from"},
    {by_series, ",\"outcome\":\"warned\",\"scope\":\"all\"", "from, until, scope and series are only for a ban"},
    {by_all, ",\"outcome\":\"banned\",\"series\":\"ffeeddccbbaa99887766554433221100\"", "series is only for a ban with scope series"},
    {by_all, ",\"outcome\":\"banned\",\"scope\":\"series\"",
     "series must be 1 to 4 calendar series ids of 32 hex digits, separated by spaces"},
};

static cases_keep_state keep;
static cases_file_state file;
static char args[ARGS_ROOM];
static char expected[ARGS_ROOM];

static const char *with(const char *rest) {
    (void)snprintf(args, sizeof args, "{\"case\":1,\"profile\":5%s}", rest);
    return args;
}

static bool given(const char *first) {
    memset(&keep, 0, sizeof keep);
    memset(&file, 0, sizeof file);
    cases_kit_at(ask_bench_time_us);
    cases_kit_open(&keep, 1, "Case", "");
    file_kit_alias(&file, 5, "guest-a");
    file_kit_role(&file, 1, 5, CASES_ROLE_SUBJECT);
    if (!ask_bench_reset() || !ask_bench_preset(&keep) || !ask_bench_preset_file(&file)) return false;
    return ask_bench_did(CASES_TOOL_OUTCOME, ASK_BENCH_OWNER, with(first));
}

static bool corrects(const correction *step) {
    if (!given(step->first)) return false;
    (void)snprintf(expected, sizeof expected, "Recorded the outcome for profile 5 in case 1: %s\n", step->shown);
    return ask_bench_answer_is(CASES_TOOL_OUTCOME, ASK_BENCH_OWNER, with(step->second), expected);
}

static bool seen_as(uint8_t action, uint8_t outcome) {
    cases_viewed seen;
    return ask_bench_viewed(&seen) && seen.action == action && seen.outcome == outcome && seen.case_id == 1u;
}

static bool refuses(const correction *step) {
    if (!given(step->first)) return false;
    (void)snprintf(expected, sizeof expected, "%s\n", step->shown);
    if (!ask_bench_refused_is(CASES_TOOL_OUTCOME, ASK_BENCH_OWNER, with(step->second), expected)) return false;
    return ask_bench_count_of(CASES_OUTCOME_SET) == 0u && seen_as(HOUSE_CASE_SET_OUTCOME, CASES_SEEN_INVALID);
}

static void t_the_same_outcome_again_keeps_what_is_left_out(ctest_t *test) {
    for (size_t index = 0; index < sizeof kept / sizeof kept[0]; index++) CHECK(test, corrects(&kept[index]));
}

static void t_another_outcome_carries_no_day_and_no_ban_over(ctest_t *test) {
    for (size_t index = 0; index < sizeof changed / sizeof changed[0]; index++) CHECK(test, corrects(&changed[index]));
}

static void t_a_correction_that_makes_no_ban_is_refused_and_audited(ctest_t *test) {
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) CHECK(test, refuses(&refused[index]));
}

static void t_a_ban_that_was_ended_does_not_come_back(ctest_t *test) {
    CHECK(test, given(by_series));
    CHECK(test, ask_bench_did(CASES_TOOL_OUTCOME, ASK_BENCH_OWNER, with(",\"outcome\":\"warned\"")));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_OUTCOME, ASK_BENCH_OWNER, with(",\"outcome\":\"banned\""),
                                     "a ban needs from and until, its first and last night\n"));
}

static void t_a_caller_without_access_learns_nothing_of_the_old_ban(ctest_t *test) {
    static const char not_found[] = "Not found: there is no case 1 that you may see.\n";
    CHECK(test, given(by_series));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_OUTCOME, ASK_BENCH_STAFF, with(",\"outcome\":\"banned\""), not_found));
    CHECK(test, given(warned));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_OUTCOME, ASK_BENCH_STAFF, with(",\"outcome\":\"banned\""), not_found));
}

static void t_an_action_without_its_text_is_audited_as_invalid(ctest_t *test) {
    CHECK(test, given(warned));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_ACTION, ASK_BENCH_OWNER, "{\"case\":1}", "what is required for a new action\n"));
    CHECK(test, seen_as(HOUSE_CASE_ADD_ACTION, CASES_SEEN_INVALID));
}

CTEST_SUITE("cases_ask_correct", {"the_same_outcome_again_keeps_what_is_left_out", t_the_same_outcome_again_keeps_what_is_left_out},
            {"another_outcome_carries_no_day_and_no_ban_over", t_another_outcome_carries_no_day_and_no_ban_over},
            {"a_correction_that_makes_no_ban_is_refused_and_audited", t_a_correction_that_makes_no_ban_is_refused_and_audited},
            {"a_ban_that_was_ended_does_not_come_back", t_a_ban_that_was_ended_does_not_come_back},
            {"a_caller_without_access_learns_nothing_of_the_old_ban", t_a_caller_without_access_learns_nothing_of_the_old_ban},
            {"an_action_without_its_text_is_audited_as_invalid", t_an_action_without_its_text_is_audited_as_invalid})
