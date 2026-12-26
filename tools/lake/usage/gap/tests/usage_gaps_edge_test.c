#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/gap/tests/gap_kit.h"

static void start_with_old_table(ctest_t *test) {
    CHECK(test, gap_kit_start(KIT_DAY_MS) && gap_kit_put("gaps.tsv", "old\n"));
}

static void check_refused(ctest_t *test, usage_gaps_rc result) {
    CHECK_EQ_U64(test, gap_kit_run(), result);
    CHECK_EQ_STR(test, gap_kit_table(), "old\n");
}

static void t_limits_out_of_order_or_damaged_are_refused(ctest_t *test) {
    start_with_old_table(test);
    gap_kit_limit("amber", "seven_day", KIT_HOUR_MS, KIT_POINT);
    gap_kit_limit("amber", "seven_day", KIT_HOUR_MS - 1, KIT_POINT);
    check_refused(test, USAGE_GAPS_TABLE);
    CHECK_EQ_U64(test, gap_kit_now()->line, 2);
    start_with_old_table(test);
    gap_kit_limit("amber", "seven_day", 0, KIT_POINT);
    gap_kit_limit("amber", "five_hour", 0, KIT_POINT);
    check_refused(test, USAGE_GAPS_TABLE);
    start_with_old_table(test);
    gap_kit_limit("birch", "seven_day", 0, KIT_POINT);
    gap_kit_limit("amber", "seven_day", 0, KIT_POINT);
    check_refused(test, USAGE_GAPS_TABLE);
    start_with_old_table(test);
    CHECK(test, gap_kit_put("limits.tsv", "amber\t\tseven_day\t5\t5\t\t0\thistory"));
    check_refused(test, USAGE_GAPS_TABLE);
}

static void t_damaged_answers_and_owners_are_refused(ctest_t *test) {
    start_with_old_table(test);
    CHECK(test, gap_kit_put("answers.tsv", "not a row\n"));
    check_refused(test, USAGE_GAPS_DAMAGED);
    start_with_old_table(test);
    CHECK(test, gap_kit_put("answers.tsv", "torn"));
    check_refused(test, USAGE_GAPS_DAMAGED);
    start_with_old_table(test);
    CHECK(test, gap_kit_put("owners.tsv", "s-2\tamber\tapp\ns-1\tamber\tapp\n"));
    check_refused(test, USAGE_GAPS_TABLE);
}

static void t_an_empty_folder_gives_an_empty_table(ctest_t *test) {
    CHECK(test, gap_kit_start(KIT_DAY_MS));
    CHECK_EQ_U64(test, gap_kit_run(), USAGE_GAPS_OK);
    CHECK_EQ_STR(test, gap_kit_table(), "");
}

static void many_accounts(uint32_t count) {
    char name[USAGE_ACCOUNT_BYTES + 1];
    uint32_t index;
    gap_kit_answer("", "s-1", 0);
    for (index = 0; index < count; index++) {
        (void)snprintf(name, sizeof name, "account-%02u", index);
        if (index % 2 == 0) gap_kit_answer(name, "s-1", 0);
        gap_kit_limit(name, "seven_day", 0, KIT_POINT);
    }
}

static void t_a_seventeenth_account_stops_with_code_5(ctest_t *test) {
    start_with_old_table(test);
    many_accounts(USAGE_GAP_ACCOUNTS);
    CHECK_EQ_U64(test, gap_kit_run(), USAGE_GAPS_OK);
    CHECK(test, strstr(gap_kit_table(), "account-15\tseven_day\t0\t0\t0\tassessed\n") != NULL);
    start_with_old_table(test);
    many_accounts(USAGE_GAP_ACCOUNTS + 1);
    check_refused(test, USAGE_GAPS_FULL);
}

static void t_a_table_that_does_not_fit_stops_with_code_5(ctest_t *test) {
    static const char row[] = "amber\tseven_day\t0\t0\t0\tassessed\n";
    start_with_old_table(test);
    gap_kit_limit("amber", "seven_day", 0, KIT_POINT);
    gap_kit_now()->text_bytes = sizeof row - 1;
    check_refused(test, USAGE_GAPS_FULL);
    gap_kit_now()->text_bytes = sizeof row;
    CHECK_EQ_U64(test, gap_kit_run(), USAGE_GAPS_OK);
    CHECK_EQ_STR(test, gap_kit_table(), row);
}

static void t_a_failing_state_folder_is_told(ctest_t *test) {
    simfs_fault_t fault = {SIMFS_FAULT_RENAME_IO, 1};
    start_with_old_table(test);
    CHECK(test, simfs_fault(gap_kit_state(), &fault));
    check_refused(test, USAGE_GAPS_OUTPUT);
}

CTEST_SUITE("usage_gaps_edge", {"limits_out_of_order_or_damaged_are_refused", t_limits_out_of_order_or_damaged_are_refused},
            {"damaged_answers_and_owners_are_refused", t_damaged_answers_and_owners_are_refused},
            {"an_empty_folder_gives_an_empty_table", t_an_empty_folder_gives_an_empty_table},
            {"a_seventeenth_account_stops_with_code_5", t_a_seventeenth_account_stops_with_code_5},
            {"a_table_that_does_not_fit_stops_with_code_5", t_a_table_that_does_not_fit_stops_with_code_5},
            {"a_failing_state_folder_is_told", t_a_failing_state_folder_is_told})
