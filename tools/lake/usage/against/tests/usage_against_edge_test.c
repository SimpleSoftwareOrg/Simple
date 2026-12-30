#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/against/tests/against_kit.h"

static const char good_answer[] = "a1\tclaude\t1767571200000\trecord\t\ts-1\t\t\t\t1000\t20000\t300\t40\t500\t60\n";
static const char good_their[] = "claude\t2026-01-05\tweek\t\t1\t2\t3\t4\n";
static char edge_text[8192];

static void check_run(ctest_t *test, const char *answers, const char *theirs, usage_against_rc expected_rc) {
    CHECK(test, against_kit_start() && against_kit_put("against.tsv", "old\n"));
    CHECK(test, answers == NULL || against_kit_put("answers.tsv", answers));
    CHECK(test, theirs == NULL || against_kit_put("theirs.tsv", theirs));
    CHECK_EQ_U64(test, usage_against_run(against_kit_now()), expected_rc);
    if (expected_rc != USAGE_AGAINST_OK) CHECK_EQ_STR(test, against_kit_table(), "old\n");
}

static void check_bad_line(ctest_t *test, const char *bad) {
    (void)snprintf(edge_text, sizeof edge_text, "%s%s", good_their, bad);
    check_run(test, good_answer, edge_text, USAGE_AGAINST_TABLE);
    CHECK_EQ_U64(test, against_kit_now()->line, 2);
}

static void t_each_wrong_line_is_named(ctest_t *test) {
    static const char *const bad_lines[] = {
        "claude\t2026-01-05\tweek\t\t1\t2\t3\t4",
        "claude\t2026-01-05\tweek\t\t1\t2\t3\n",
        "claude\t2026-01-05\tweek\t\t1\t2\t3\t4\t5\n",
        "\n",
        "codex\t2026-01-05\tweek\t\t1\t2\t3\t4\n",
        "\t2026-01-05\tweek\t\t1\t2\t3\t4\n",
        "claude\t2026-01-05\tmonth\t\t1\t2\t3\t4\n",
        "claude\t2026-1-05\tweek\t\t1\t2\t3\t4\n",
        "claude\t2026-01-05\tweek\tx\t1\t2\t3\t4\n",
        "claude\t2026-01-05\tday\t2026-01-04\t1\t2\t3\t4\n",
        "claude\t2026-01-05\tday\t2026-01-12\t1\t2\t3\t4\n",
        "claude\t2026-01-05\tday\tx\t1\t2\t3\t4\n",
        "claude\t2026-01-05\tsession\t\t1\t2\t3\t4\n",
        "claude\t2026-01-05\tsession\t01234567890123456789012345678901234567890123456789012345678901234\t1\t2\t3\t4\n",
        "claude\t2026-01-05\tsession\ta\007b\t1\t2\t3\t4\n",
        "agy\t2026-01-05\tweek\t\t01\t2\t3\t4\n",
        "agy\t2026-01-05\tweek\t\t-1\t2\t3\t4\n",
        "agy\t2026-01-05\tweek\t\t1.5\t2\t3\t4\n",
        "agy\t2026-01-05\tweek\t\t10000000000001\t2\t3\t4\n",
        "claude\t2026-01-05\tweek\t\t1\t2\t3\t4\n",
    };
    size_t place;
    for (place = 0; place < sizeof bad_lines / sizeof bad_lines[0]; place++) check_bad_line(test, bad_lines[place]);
}

static void t_another_week_is_passed_over(ctest_t *test) {
    static const char theirs[] =
        "claude\t2025-12-29\tsession\ts-1\t\t\t9\t\n"
        "claude\t2026-01-05\tweek\t\t\t\t1\t\n";
    check_run(test, good_answer, theirs, USAGE_AGAINST_OK);
    CHECK(test, strstr(against_kit_table(), "claude\tsession\ts-1\tcache_write\t340\t\t\tlook\t0\n") != NULL);
}

static void t_an_answer_without_a_session(ctest_t *test) {
    static const char answer[] = "a1\tclaude\t1767571200000\trecord\t\t\t\t\t\t1000\t20000\t300\t40\t500\t60\n";
    static const char theirs[] = "claude\t2026-01-05\tweek\t\t1\t\t\t\n";
    check_run(test, answer, theirs, USAGE_AGAINST_OK);
    CHECK(test, strstr(against_kit_table(), "claude\tsession\t(no session)\tfresh\t1000\t\t\tlook\t0\n") != NULL);
}

static size_t many_sessions(uint32_t sessions) {
    size_t length = 0;
    uint32_t index;
    for (index = 0; index < sessions; index++) {
        length += (size_t)snprintf(edge_text + length, sizeof edge_text - length,
                                   "a%u\tclaude\t1767571200000\trecord\t\ts-%u\t\t\t\t1\t0\t0\t0\t0\t0\n", index, index);
    }
    return length;
}

static void t_a_full_table_and_a_sum_too_large(ctest_t *test) {
    static const char huge_one[] = "a1\tclaude\t1767571200000\trecord\t\ts-1\t\t\t\t10000000000000\t0\t0\t0\t0\t0\n";
    static const char huge_two[] =
        "a1\tclaude\t1767571200000\trecord\t\ts-1\t\t\t\t10000000000000\t0\t0\t0\t0\t0\n"
        "a2\tclaude\t1767571200000\trecord\t\ts-1\t\t\t\t1\t0\t0\t0\t0\t0\n";
    CHECK(test, many_sessions(AGAINST_KIT_GROUPS - 2) < sizeof edge_text);
    check_run(test, edge_text, NULL, USAGE_AGAINST_OK);
    CHECK_EQ_U64(test, against_kit_now()->count, AGAINST_KIT_GROUPS);
    CHECK(test, many_sessions(AGAINST_KIT_GROUPS - 1) < sizeof edge_text);
    check_run(test, edge_text, NULL, USAGE_AGAINST_FULL);
    check_run(test, huge_one, NULL, USAGE_AGAINST_OK);
    check_run(test, huge_two, NULL, USAGE_AGAINST_FULL);
}

static void t_damaged_answers_are_refused(ctest_t *test) {
    check_run(test, "not a row\n", NULL, USAGE_AGAINST_DAMAGED);
    (void)snprintf(edge_text, sizeof edge_text, "%sorn", good_answer);
    check_run(test, edge_text, NULL, USAGE_AGAINST_DAMAGED);
}

static void t_a_failing_state_folder_is_told(ctest_t *test) {
    simfs_fault_t fault = {SIMFS_FAULT_RENAME_IO, 1};
    CHECK(test, against_kit_start() && against_kit_put("answers.tsv", good_answer) && against_kit_put("against.tsv", "old\n"));
    CHECK(test, simfs_fault(against_kit_state(), &fault));
    CHECK_EQ_U64(test, usage_against_run(against_kit_now()), USAGE_AGAINST_OUTPUT_FAILED);
    CHECK_EQ_STR(test, against_kit_table(), "old\n");
}

CTEST_SUITE("usage_against_edge", {"each_wrong_line_is_named", t_each_wrong_line_is_named},
            {"another_week_is_passed_over", t_another_week_is_passed_over},
            {"an_answer_without_a_session", t_an_answer_without_a_session},
            {"a_full_table_and_a_sum_too_large", t_a_full_table_and_a_sum_too_large},
            {"damaged_answers_are_refused", t_damaged_answers_are_refused},
            {"a_failing_state_folder_is_told", t_a_failing_state_folder_is_told})
