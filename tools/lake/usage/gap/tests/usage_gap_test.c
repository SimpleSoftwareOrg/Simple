#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/gap/tests/gap_kit.h"

static void check_table(ctest_t *test, const char *table) {
    CHECK_EQ_U64(test, gap_kit_run(), USAGE_GAPS_OK);
    CHECK_EQ_STR(test, gap_kit_table(), table);
}

static void two_samples(ctest_t *test, uint32_t first_ppm, uint32_t second_ppm) {
    CHECK(test, gap_kit_start(KIT_DAY_MS));
    gap_kit_limit("amber", "seven_day", 10 * KIT_HOUR_MS, first_ppm);
    gap_kit_limit("amber", "seven_day", 11 * KIT_HOUR_MS, second_ppm);
}

static void t_a_rise_without_answers_is_not_explained(ctest_t *test) {
    two_samples(test, 10 * KIT_POINT, 15 * KIT_POINT);
    gap_kit_limit("amber", "seven_day", 12 * KIT_HOUR_MS, 22 * KIT_POINT);
    check_table(test, "amber\tseven_day\t120000\t120000\t0\tassessed\n");
    gap_kit_answer("amber", "s-1", 10 * KIT_HOUR_MS + 15 * KIT_MINUTE_MS);
    check_table(test, "amber\tseven_day\t120000\t70000\t0\tassessed\n");
}

static void t_use_after_a_drop_is_counted(ctest_t *test) {
    two_samples(test, 65 * KIT_POINT, 7 * KIT_POINT);
    check_table(test, "amber\tseven_day\t70000\t70000\t0\tassessed\n");
    two_samples(test, 5 * KIT_POINT, 4 * KIT_POINT);
    check_table(test, "amber\tseven_day\t40000\t40000\t0\tassessed\n");
    two_samples(test, 5 * KIT_POINT, 4 * KIT_POINT + 1);
    check_table(test, "amber\tseven_day\t0\t0\t0\tassessed\n");
}

static void check_answer_at(ctest_t *test, int64_t after_ms, const char *table) {
    two_samples(test, 10 * KIT_POINT, 15 * KIT_POINT);
    gap_kit_answer("amber", "s-1", after_ms);
    check_table(test, table);
}

static void t_an_answer_30_minutes_before_explains_one_step_earlier_does_not(ctest_t *test) {
    static const char explained[] = "amber\tseven_day\t50000\t0\t0\tassessed\n";
    static const char unexplained[] = "amber\tseven_day\t50000\t50000\t0\tassessed\n";
    int64_t first = 10 * KIT_HOUR_MS - 30 * KIT_MINUTE_MS;
    int64_t last = 11 * KIT_HOUR_MS;
    check_answer_at(test, first, explained);
    check_answer_at(test, first - 1, unexplained);
    check_answer_at(test, last, explained);
    check_answer_at(test, last + 10 * KIT_MINUTE_MS, unexplained);
}

static void t_a_rise_at_an_answer_without_an_account_is_in_the_second_number(ctest_t *test) {
    two_samples(test, 10 * KIT_POINT, 15 * KIT_POINT);
    gap_kit_limit("amber", "seven_day", 20 * KIT_HOUR_MS, 18 * KIT_POINT);
    gap_kit_answer("", "s-1", 10 * KIT_HOUR_MS);
    check_table(test, "amber\tseven_day\t80000\t80000\t50000\tassessed\n");
    gap_kit_answer("amber", "s-2", 10 * KIT_HOUR_MS);
    check_table(test, "amber\tseven_day\t80000\t30000\t0\tassessed\n");
}

static void t_a_pinned_session_moves_its_answers_to_the_account(ctest_t *test) {
    two_samples(test, 10 * KIT_POINT, 15 * KIT_POINT);
    gap_kit_answer("", "s-1", 10 * KIT_HOUR_MS);
    CHECK(test, gap_kit_put("owners.tsv", "s-2\tamber\tapp\n"));
    check_table(test, "amber\tseven_day\t50000\t50000\t50000\tassessed\n");
    CHECK(test, gap_kit_put("owners.tsv", "s-1\tamber\tpin\ns-2\tamber\tapp\n"));
    check_table(test, "amber\tseven_day\t50000\t0\t0\tassessed\n");
}

static void t_an_account_with_file_times_is_not_assessed(ctest_t *test) {
    two_samples(test, 10 * KIT_POINT, 15 * KIT_POINT);
    gap_kit_limit("birch", "lamp-weekly", 10 * KIT_HOUR_MS, 10 * KIT_POINT);
    gap_kit_limit("birch", "lamp-weekly", 11 * KIT_HOUR_MS, 12 * KIT_POINT);
    gap_kit_answer("birch", "s-1", 0);
    gap_kit_file_answer("birch", 2 * KIT_DAY_MS);
    check_table(test, "amber\tseven_day\t50000\t50000\t0\tassessed\nbirch\tlamp-weekly\t20000\t\t\tnot-assessed\n");
}

static void t_a_file_time_older_than_400_days_marks_no_account(ctest_t *test) {
    two_samples(test, 10 * KIT_POINT, 15 * KIT_POINT);
    gap_kit_file_answer("amber", KIT_DAY_MS - (int64_t)USAGE_GAP_STEPS * USAGE_GAP_STEP_MS);
    check_table(test, "amber\tseven_day\t50000\t50000\t0\tassessed\n");
    CHECK_EQ_U64(test, gap_kit_now()->gap->outside, 1);
}

static void t_the_account_in_the_row_beats_the_owner(ctest_t *test) {
    two_samples(test, 10 * KIT_POINT, 15 * KIT_POINT);
    gap_kit_answer("birch", "s-1", 10 * KIT_HOUR_MS);
    CHECK(test, gap_kit_put("owners.tsv", "s-1\tamber\tpin\n"));
    check_table(test, "amber\tseven_day\t50000\t50000\t0\tassessed\n");
}

static void t_refusals_and_anchors_change_nothing(ctest_t *test) {
    CHECK(test, gap_kit_start(KIT_DAY_MS));
    gap_kit_limit("amber", "seven_day", 10 * KIT_HOUR_MS, 10 * KIT_POINT);
    gap_kit_shareless("amber", true, 10 * KIT_HOUR_MS + KIT_MINUTE_MS);
    gap_kit_shareless("amber", false, 10 * KIT_HOUR_MS + 2 * KIT_MINUTE_MS);
    gap_kit_limit("amber", "seven_day", 11 * KIT_HOUR_MS, 15 * KIT_POINT);
    gap_kit_shareless("birch", true, 10 * KIT_HOUR_MS);
    check_table(test, "amber\tseven_day\t50000\t50000\t0\tassessed\n");
}

static void check_outside(ctest_t *test, int64_t age_steps, uint64_t outside) {
    static const usage_gap_account untouched;
    const usage_gap *gap;
    CHECK(test, gap_kit_start(500 * (int64_t)KIT_DAY_MS));
    gap_kit_answer("amber", "s-1", 500 * (int64_t)KIT_DAY_MS - age_steps * USAGE_GAP_STEP_MS);
    check_table(test, "");
    gap = gap_kit_now()->gap;
    CHECK_EQ_U64(test, gap->outside, outside);
    CHECK_EQ_U64(test, memcmp(gap->accounts[1].steps, untouched.steps, sizeof untouched.steps) == 0, outside);
    CHECK(test, memcmp(&gap->accounts[0], &untouched, sizeof untouched) == 0);
    CHECK(test, memcmp(&gap->accounts[2], &untouched, sizeof untouched) == 0);
}

static void t_an_answer_older_than_400_days_is_counted_and_not_kept(ctest_t *test) {
    check_outside(test, USAGE_GAP_STEPS - 1, 0);
    check_outside(test, USAGE_GAP_STEPS, 1);
    check_outside(test, USAGE_GAP_STEPS + 1000, 1);
    check_outside(test, 0, 0);
    check_outside(test, -1, 1);
}

static void check_rise_from(ctest_t *test, int64_t age_steps, const char *table) {
    int64_t now = 500 * (int64_t)KIT_DAY_MS;
    CHECK(test, gap_kit_start(now));
    gap_kit_limit("amber", "seven_day", now - age_steps * USAGE_GAP_STEP_MS, 10 * KIT_POINT);
    gap_kit_limit("amber", "seven_day", now - age_steps * USAGE_GAP_STEP_MS + KIT_HOUR_MS, 15 * KIT_POINT);
    check_table(test, table);
}

static void t_a_rise_that_leaves_the_400_days_is_not_judged(ctest_t *test) {
    check_rise_from(test, USAGE_GAP_STEPS - 4, "amber\tseven_day\t50000\t50000\t0\tassessed\n");
    check_rise_from(test, USAGE_GAP_STEPS - 3, "amber\tseven_day\t0\t0\t0\tassessed\n");
    check_rise_from(test, 6, "amber\tseven_day\t50000\t50000\t0\tassessed\n");
    check_rise_from(test, 5, "amber\tseven_day\t0\t0\t0\tassessed\n");
}

static void t_accounts_and_weekly_windows_are_apart(ctest_t *test) {
    CHECK(test, gap_kit_start(KIT_DAY_MS));
    gap_kit_limit("amber", "five_hour", 10 * KIT_HOUR_MS, 10 * KIT_POINT);
    gap_kit_limit("amber", "five_hour", 11 * KIT_HOUR_MS, 20 * KIT_POINT);
    gap_kit_limit("amber", "seven_day", 10 * KIT_HOUR_MS, 10 * KIT_POINT);
    gap_kit_limit("amber", "seven_day", 11 * KIT_HOUR_MS, 15 * KIT_POINT);
    gap_kit_limit("amber", "seven_day_lamp", 10 * KIT_HOUR_MS, 30 * KIT_POINT);
    gap_kit_limit("amber", "seven_day_lamp", 11 * KIT_HOUR_MS, 32 * KIT_POINT);
    gap_kit_limit("birch", "seven_day", 10 * KIT_HOUR_MS, 50 * KIT_POINT);
    gap_kit_limit("birch", "seven_day", 11 * KIT_HOUR_MS, 53 * KIT_POINT);
    gap_kit_answer("amber", "s-1", 11 * KIT_HOUR_MS);
    check_table(test, "amber\tseven_day\t50000\t0\t0\tassessed\namber\tseven_day_lamp\t20000\t0\t0\tassessed\n"
                      "birch\tseven_day\t30000\t30000\t0\tassessed\n");
}

static void t_of_two_samples_at_one_time_the_first_counts(ctest_t *test) {
    two_samples(test, 10 * KIT_POINT, 15 * KIT_POINT);
    gap_kit_limit("amber", "seven_day", 11 * KIT_HOUR_MS, 40 * KIT_POINT);
    gap_kit_limit("amber", "seven_day", 12 * KIT_HOUR_MS, 16 * KIT_POINT);
    check_table(test, "amber\tseven_day\t60000\t60000\t0\tassessed\n");
}

CTEST_SUITE("usage_gap", {"a_rise_without_answers_is_not_explained", t_a_rise_without_answers_is_not_explained},
            {"use_after_a_drop_is_counted", t_use_after_a_drop_is_counted},
            {"an_answer_30_minutes_before_explains_one_step_earlier_does_not",
             t_an_answer_30_minutes_before_explains_one_step_earlier_does_not},
            {"a_rise_at_an_answer_without_an_account_is_in_the_second_number",
             t_a_rise_at_an_answer_without_an_account_is_in_the_second_number},
            {"a_pinned_session_moves_its_answers_to_the_account", t_a_pinned_session_moves_its_answers_to_the_account},
            {"an_account_with_file_times_is_not_assessed", t_an_account_with_file_times_is_not_assessed},
            {"a_file_time_older_than_400_days_marks_no_account", t_a_file_time_older_than_400_days_marks_no_account},
            {"the_account_in_the_row_beats_the_owner", t_the_account_in_the_row_beats_the_owner},
            {"refusals_and_anchors_change_nothing", t_refusals_and_anchors_change_nothing},
            {"an_answer_older_than_400_days_is_counted_and_not_kept", t_an_answer_older_than_400_days_is_counted_and_not_kept},
            {"a_rise_that_leaves_the_400_days_is_not_judged", t_a_rise_that_leaves_the_400_days_is_not_judged},
            {"accounts_and_weekly_windows_are_apart", t_accounts_and_weekly_windows_are_apart},
            {"of_two_samples_at_one_time_the_first_counts", t_of_two_samples_at_one_time_the_first_counts})
