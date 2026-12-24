#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/collect/tests/collect_kit.h"

static const char answers[] = "answers.tsv";
static const char refusals[] = "refusals.tsv";

static const usage_counts *counts(void) {
    return &collect_kit_now()->counts;
}

static void t_a_line_longer_than_the_window_is_counted_and_skipped(ctest_t *test) {
    CHECK(test, collect_kit_start());
    collect_kit_long_line("/a", COLLECT_KIT_WINDOW_BYTES + 1);
    collect_kit_answer("/a", "msg_1", 7);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    CHECK_EQ_STR(test, collect_kit_table(answers), collect_kit_row("msg_1", 7));
    CHECK_EQ_U64(test, counts()->too_long, 1);
    CHECK_EQ_U64(test, counts()->lines, 1);
    CHECK(test, collect_kit_start());
    collect_kit_long_line("/a", COLLECT_KIT_WINDOW_BYTES);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    CHECK_EQ_U64(test, counts()->too_long, 0);
    CHECK_EQ_U64(test, counts()->lines, 1);
}

static void t_an_unfinished_last_line_is_left_for_later(ctest_t *test) {
    CHECK(test, collect_kit_start());
    collect_kit_answer("/a", "msg_1", 7);
    collect_kit_answer("/a", "msg_2", 8);
    collect_kit_growth("/a", 1);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    CHECK_EQ_STR(test, collect_kit_table(answers), collect_kit_row("msg_1", 7));
    CHECK_EQ_U64(test, counts()->malformed, 0);
    collect_kit_growth("/a", 0);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    CHECK_EQ_U64(test, collect_kit_rows(answers), 2);
}

static void t_a_full_set_stops_with_code_5(ctest_t *test) {
    CHECK(test, collect_kit_start());
    collect_kit_now()->seen.capacity = 2;
    collect_kit_answer("/a", "msg_1", 7);
    collect_kit_answer("/a", "msg_2", 8);
    collect_kit_answer("/a", "msg_1", 7);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    collect_kit_answer("/a", "msg_3", 9);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_FULL);
    CHECK_EQ_U64(test, collect_kit_rows(answers), 2);
    collect_kit_now()->seen.capacity = 1;
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_FULL);
    CHECK_EQ_U64(test, collect_kit_rows(answers), 2);
}

static void t_rows_before_a_full_set_are_written(ctest_t *test) {
    CHECK(test, collect_kit_start());
    collect_kit_now()->seen.capacity = 1;
    collect_kit_answer("/a", "msg_1", 7);
    collect_kit_answer("/a", "msg_2", 8);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_FULL);
    CHECK_EQ_STR(test, collect_kit_table(answers), collect_kit_row("msg_1", 7));
}

static void t_a_missing_file_does_not_stop_the_others(ctest_t *test) {
    CHECK(test, collect_kit_start());
    collect_kit_answer("/a", "msg_1", 7);
    collect_kit_file("/b", NULL);
    collect_kit_answer("/c", "msg_2", 8);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_SOURCE);
    CHECK_EQ_U64(test, collect_kit_rows(answers), 2);
    CHECK_EQ_U64(test, counts()->files, 2);
    CHECK_EQ_U64(test, counts()->unreadable, 1);
}

static void check_damaged(ctest_t *test, const char *name, const char *text) {
    CHECK(test, collect_kit_start());
    collect_kit_answer("/a", "msg_1", 7);
    CHECK(test, collect_kit_put_table(name, text));
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_DAMAGED);
    CHECK_EQ_STR(test, collect_kit_table(name), text);
    CHECK_EQ_U64(test, counts()->lines, 0);
}

static void t_a_damaged_row_stops_with_code_3_and_changes_nothing(ctest_t *test) {
    static char twice[2 * USAGE_ANSWER_LINE_BYTES];
    static char wide[COLLECT_KIT_WINDOW_BYTES + 2];
    (void)snprintf(twice, sizeof twice, "%s%s", collect_kit_row("msg_9", 1), collect_kit_row("msg_9", 1));
    memset(wide, 'x', COLLECT_KIT_WINDOW_BYTES);
    wide[COLLECT_KIT_WINDOW_BYTES] = '\n';
    check_damaged(test, answers, "not a row\n");
    check_damaged(test, answers, "\n");
    check_damaged(test, answers, "not a row\ntorn");
    check_damaged(test, answers, twice);
    check_damaged(test, answers, wide);
    check_damaged(test, refusals, "not a row\n");
}

static void t_lines_that_give_no_record_are_counted(ctest_t *test) {
    CHECK(test, collect_kit_start());
    collect_kit_text("/a", "{\"usage\":\n");
    collect_kit_text("/a", "{\"broken\":\n");
    collect_kit_text("/a", "{\"type\":\"assistant\",\"message\":{\"id\":\"msg_1\",\"usage\":{}}}\n");
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    CHECK_EQ_U64(test, counts()->lines, 3);
    CHECK_EQ_U64(test, counts()->malformed, 1);
    CHECK_EQ_U64(test, counts()->odd, 1);
    CHECK_EQ_STR(test, collect_kit_table(answers), "no such table");
}

static void t_a_block_that_holds_no_row_is_told(ctest_t *test) {
    CHECK(test, collect_kit_start());
    collect_kit_now()->tables[USAGE_ANSWERS].capacity = 40;
    collect_kit_answer("/a", "msg_1", 7);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OUTPUT);
    CHECK_EQ_STR(test, collect_kit_table(answers), "no such table");
}

CTEST_SUITE("usage_collect_edge",
            {"a_line_longer_than_the_window_is_counted_and_skipped", t_a_line_longer_than_the_window_is_counted_and_skipped},
            {"an_unfinished_last_line_is_left_for_later", t_an_unfinished_last_line_is_left_for_later},
            {"a_full_set_stops_with_code_5", t_a_full_set_stops_with_code_5},
            {"rows_before_a_full_set_are_written", t_rows_before_a_full_set_are_written},
            {"a_missing_file_does_not_stop_the_others", t_a_missing_file_does_not_stop_the_others},
            {"a_damaged_row_stops_with_code_3_and_changes_nothing", t_a_damaged_row_stops_with_code_3_and_changes_nothing},
            {"lines_that_give_no_record_are_counted", t_lines_that_give_no_record_are_counted},
            {"a_block_that_holds_no_row_is_told", t_a_block_that_holds_no_row_is_told})
