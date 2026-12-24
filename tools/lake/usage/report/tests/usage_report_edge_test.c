#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/report/tests/report_kit.h"

static const char one[] = "msg_1\tclaude\t1700000000000\trecord\t\ts-1\t\t\tmodel-a\t1\t0\t0\t0\t0\t0\n";
static char text[8192];

static void check_run(ctest_t *test, const char *prices, const char *answers, usage_report_rc result) {
    CHECK(test, report_kit_start(prices) && report_kit_put("answers.tsv", answers) && report_kit_put("tokens.tsv", "old\n"));
    CHECK_EQ_U64(test, usage_report_run(report_kit_now()), result);
    if (result != USAGE_REPORT_OK) CHECK_EQ_STR(test, report_kit_table(), "old\n");
}

static void t_a_sum_above_64_bits_stops_without_a_table(ctest_t *test) {
    static const char dear[] = "model-a\t2023-01-01\t0\t18446744073709551615\t0\t0\t0\t0\tinvented\n";
    static const char much[] = "msg_1\tclaude\t1700000000000\trecord\t\ts-1\t\t\tmodel-b\t18446744073709551615\t0\t0\t0\t0\t0\n"
                               "msg_2\tclaude\t1700000000000\trecord\t\ts-1\t\t\tmodel-b\t1\t0\t0\t0\t0\t0\n";
    check_run(test, dear, one, USAGE_REPORT_OK);
    (void)snprintf(text, sizeof text, "%s%s", one, "msg_2\tclaude\t1700000000000\trecord\t\ts-1\t\t\tmodel-a\t1\t0\t0\t0\t0\t0\n");
    check_run(test, dear, text, USAGE_REPORT_FULL);
    check_run(test, dear, "msg_1\tclaude\t1700000000000\trecord\t\ts-1\t\t\tmodel-a\t2\t0\t0\t0\t0\t0\n", USAGE_REPORT_FULL);
    check_run(test, "", much, USAGE_REPORT_FULL);
}

static size_t many_sessions(uint32_t sessions) {
    size_t length = 0;
    uint32_t index;
    for (index = 0; index < sessions; index++) {
        length += (size_t)snprintf(text + length, sizeof text - length,
                                   "msg_%u\tclaude\t1700000000000\trecord\t\ts-%u\t\t\tmodel-a\t1\t0\t0\t0\t0\t0\n", index, index);
    }
    return length;
}

static void t_a_full_group_table_stops_with_code_5(ctest_t *test) {
    CHECK(test, many_sessions(REPORT_KIT_GROUPS - 5) < sizeof text);
    check_run(test, "", text, USAGE_REPORT_OK);
    CHECK_EQ_U64(test, report_kit_now()->count, REPORT_KIT_GROUPS);
    CHECK(test, many_sessions(REPORT_KIT_GROUPS - 4) < sizeof text);
    check_run(test, "", text, USAGE_REPORT_FULL);
}

static void check_owners(ctest_t *test, const char *owners, usage_report_rc result) {
    CHECK(test, report_kit_start("") && report_kit_put("answers.tsv", one));
    CHECK(test, owners == NULL || report_kit_put("owners.tsv", owners));
    CHECK_EQ_U64(test, usage_report_run(report_kit_now()), result);
}

static void t_a_bad_owner_table_is_refused_and_a_missing_one_is_allowed(ctest_t *test) {
    check_owners(test, NULL, USAGE_REPORT_OK);
    CHECK(test, strstr(report_kit_table(), "account\t(no account)\t1\t") != NULL);
    check_owners(test, "s-2\tamber\tapp\ns-1\tamber\tapp\n", USAGE_REPORT_TABLE);
    check_owners(test, "s-1\tamber\tapp\ns-1\tbirch\tapp\n", USAGE_REPORT_TABLE);
    CHECK_EQ_STR(test, report_kit_table(), "no table");
}

static void t_damaged_answers_are_refused(ctest_t *test) {
    check_run(test, "", "not a row\n", USAGE_REPORT_DAMAGED);
    (void)snprintf(text, sizeof text, "%sorn", one);
    check_run(test, "", text, USAGE_REPORT_DAMAGED);
    CHECK(test, report_kit_start(""));
    CHECK_EQ_U64(test, usage_report_run(report_kit_now()), USAGE_REPORT_OK);
    CHECK_EQ_STR(test, report_kit_table(), "");
}

static void t_a_failing_state_folder_is_told(ctest_t *test) {
    simfs_fault_t fault = {SIMFS_FAULT_RENAME_IO, 1};
    CHECK(test, report_kit_start("") && report_kit_put("answers.tsv", one) && report_kit_put("tokens.tsv", "old\n"));
    CHECK(test, simfs_fault(report_kit_state(), &fault));
    CHECK_EQ_U64(test, usage_report_run(report_kit_now()), USAGE_REPORT_OUTPUT);
    CHECK_EQ_STR(test, report_kit_table(), "old\n");
}

CTEST_SUITE("usage_report_edge", {"a_sum_above_64_bits_stops_without_a_table", t_a_sum_above_64_bits_stops_without_a_table},
            {"a_full_group_table_stops_with_code_5", t_a_full_group_table_stops_with_code_5},
            {"a_bad_owner_table_is_refused_and_a_missing_one_is_allowed", t_a_bad_owner_table_is_refused_and_a_missing_one_is_allowed},
            {"damaged_answers_are_refused", t_damaged_answers_are_refused},
            {"a_failing_state_folder_is_told", t_a_failing_state_folder_is_told})
