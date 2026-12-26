#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/collect/tests/collect_kit.h"

static const char answers[] = "answers.tsv";
static const char refusals[] = "refusals.tsv";
static char kept[65536];

static const usage_counts *counts(void) {
    return &collect_kit_now()->counts;
}

static void keep(const char *text) {
    kept[0] = '\0';
    strncat(kept, text, sizeof kept - 1);
}

static void add_row(const char *answer_id, uint64_t output) {
    strncat(kept, collect_kit_row(answer_id, output), sizeof kept - 1 - strlen(kept));
}

static void three_files(void) {
    collect_kit_answer("/a", "msg_1", 7);
    collect_kit_answer("/a", "msg_1", 7);
    collect_kit_refusal("/a");
    collect_kit_answer("/a", "msg_1", 7);
    collect_kit_answer("/a", "msg_2", 8);
    collect_kit_answer("/b", "msg_1", 7);
    collect_kit_answer("/b", "msg_3", 9);
    collect_kit_answer("/c", "msg_4", 10);
    collect_kit_answer("/c", "msg_5", 11);
}

static void t_an_answer_on_three_lines_in_two_files_is_one_row(ctest_t *test) {
    CHECK(test, collect_kit_start());
    collect_kit_answer("/a", "msg_1", 7);
    collect_kit_answer("/a", "msg_1", 7);
    collect_kit_text("/a", "{\"type\":\"user\"}\n");
    collect_kit_answer("/b", "msg_1", 7);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    CHECK_EQ_STR(test, collect_kit_table(answers), collect_kit_row("msg_1", 7));
    CHECK_EQ_U64(test, counts()->files, 2);
    CHECK_EQ_U64(test, counts()->lines, 4);
    CHECK_EQ_U64(test, counts()->answers, 1);
    CHECK_EQ_U64(test, counts()->repeats, 2);
}

static void t_a_second_run_adds_nothing(ctest_t *test) {
    CHECK(test, collect_kit_start());
    three_files();
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    CHECK_EQ_U64(test, counts()->answers, 5);
    keep(collect_kit_table(answers));
    collect_kit_drop_table("marks");
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    CHECK_EQ_STR(test, collect_kit_table(answers), kept);
    CHECK_EQ_U64(test, counts()->answers, 0);
    CHECK_EQ_U64(test, counts()->repeats, 8);
}

static void t_new_answers_are_added_behind_the_old_ones(ctest_t *test) {
    CHECK(test, collect_kit_start());
    collect_kit_answer("/a", "msg_1", 7);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    collect_kit_answer("/a", "msg_2", 8);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    keep("");
    add_row("msg_1", 7);
    add_row("msg_2", 8);
    CHECK_EQ_STR(test, collect_kit_table(answers), kept);
}

static void t_the_same_id_with_other_tokens_is_counted_as_different(ctest_t *test) {
    CHECK(test, collect_kit_start());
    collect_kit_answer("/a", "msg_1", 7);
    collect_kit_answer("/b", "msg_1", 8);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    CHECK_EQ_STR(test, collect_kit_table(answers), collect_kit_row("msg_1", 7));
    CHECK_EQ_U64(test, counts()->different, 1);
    CHECK_EQ_U64(test, counts()->repeats, 0);
}

static void t_a_torn_last_row_is_cut_and_written_again(ctest_t *test) {
    static const char torn_refusal[] = "\tsession-1\tseven_day\t17000";
    CHECK(test, collect_kit_start());
    collect_kit_answer("/a", "msg_1", 7);
    collect_kit_answer("/a", "msg_2", 8);
    keep("");
    add_row("msg_1", 7);
    add_row("msg_2", 8);
    kept[strlen(kept) - 1] = '\0';
    CHECK(test, collect_kit_put_table(answers, kept) && collect_kit_put_table(refusals, torn_refusal));
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    strncat(kept, "\n", 2);
    CHECK_EQ_STR(test, collect_kit_table(answers), kept);
    CHECK_EQ_STR(test, collect_kit_table(refusals), "");
    CHECK_EQ_U64(test, counts()->answers, 1);
}

static void t_a_refused_call_goes_to_its_own_table(ctest_t *test) {
    CHECK(test, collect_kit_start());
    collect_kit_refusal("/a");
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    CHECK_EQ_STR(test, collect_kit_table(refusals), "\tsession-1\tseven_day\t1700000000000\t\t1700000100000\t1\ttranscript\n");
    CHECK_EQ_STR(test, collect_kit_table(answers), "no such table");
    CHECK_EQ_U64(test, counts()->refused, 1);
    CHECK_EQ_U64(test, counts()->answers, 0);
}

static void stop_at(ctest_t *test, simfs_fault_kind_t kind, uint64_t place) {
    simfs_fault_t fault = {kind, place};
    CHECK(test, collect_kit_start());
    three_files();
    CHECK(test, simfs_fault(collect_kit_state(), &fault));
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OUTPUT);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    CHECK_EQ_STR(test, collect_kit_table(answers), kept);
    CHECK(test, collect_kit_rows(refusals) >= 1);
}

static void t_a_stop_at_any_step_doubles_and_loses_nothing(ctest_t *test) {
    uint64_t steps;
    uint64_t place;
    CHECK(test, collect_kit_start());
    three_files();
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    keep(collect_kit_table(answers));
    steps = simfs_steps(collect_kit_state());
    CHECK_EQ_U64(test, steps, 14);
    for (place = 1; place <= steps; place++) stop_at(test, SIMFS_FAULT_CRASH, place);
    for (place = 0; place < 80; place++) stop_at(test, SIMFS_FAULT_TORN_APPEND, place);
}

CTEST_SUITE("usage_collect",
            {"an_answer_on_three_lines_in_two_files_is_one_row", t_an_answer_on_three_lines_in_two_files_is_one_row},
            {"a_second_run_adds_nothing", t_a_second_run_adds_nothing},
            {"new_answers_are_added_behind_the_old_ones", t_new_answers_are_added_behind_the_old_ones},
            {"the_same_id_with_other_tokens_is_counted_as_different", t_the_same_id_with_other_tokens_is_counted_as_different},
            {"a_torn_last_row_is_cut_and_written_again", t_a_torn_last_row_is_cut_and_written_again},
            {"a_refused_call_goes_to_its_own_table", t_a_refused_call_goes_to_its_own_table},
            {"a_stop_at_any_step_doubles_and_loses_nothing", t_a_stop_at_any_step_doubles_and_loses_nothing})
