#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/collect/tests/collect_kit.h"

static const char answers[] = "answers.tsv";
static const char marks[] = "marks";
static char kept[8192];
static char whole_text[4096];
static char part_text[4096];

static const usage_counts *counts(void) {
    return &collect_kit_now()->counts;
}

static void keep(void) {
    kept[0] = '\0';
    strncat(kept, collect_kit_table(answers), sizeof kept - 1);
}

static void two_files(void) {
    collect_kit_answer("/a", "msg_1", 7);
    collect_kit_answer("/a", "msg_2", 8);
    collect_kit_answer("/b", "msg_3", 9);
}

static void grow(void) {
    collect_kit_answer("/a", "msg_4", 10);
    collect_kit_answer("/b", "msg_1", 7);
    collect_kit_answer("/b", "msg_5", 11);
    collect_kit_answer("/c", "msg_6", 12);
}

static void check_run(ctest_t *test, uint64_t files, uint64_t unchanged, uint64_t new_answers) {
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    CHECK_EQ_U64(test, counts()->files, files);
    CHECK_EQ_U64(test, counts()->unchanged, unchanged);
    CHECK_EQ_U64(test, counts()->answers, new_answers);
}

static size_t three_answers(ctest_t *test) {
    static const char *const names[] = {"msg_1", "msg_2", "msg_3"};
    uint32_t index;
    whole_text[0] = '\0';
    for (index = 0; index < 3; index++) {
        (void)snprintf(whole_text + strlen(whole_text), sizeof whole_text - strlen(whole_text),
                       "{\"type\":\"assistant\",\"timestamp\":\"2023-11-14T22:13:20.000Z\",\"message\":{\"id\":\"%s\","
                       "\"model\":\"model-a\",\"usage\":{\"input_tokens\":3,\"output_tokens\":5}}}\n",
                       names[index]);
    }
    CHECK(test, collect_kit_start());
    collect_kit_file("/a", whole_text);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    CHECK_EQ_U64(test, collect_kit_rows(answers), 3);
    keep();
    return strlen(whole_text);
}

static void cut_at(ctest_t *test, size_t place) {
    uint64_t seen_lines;
    memcpy(part_text, whole_text, place);
    part_text[place] = '\0';
    CHECK(test, collect_kit_start());
    collect_kit_file("/a", part_text);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    seen_lines = counts()->lines;
    collect_kit_text("/a", whole_text + place);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    CHECK_EQ_STR(test, collect_kit_table(answers), kept);
    CHECK_EQ_U64(test, seen_lines + counts()->lines, 3);
}

static void t_a_last_line_cut_at_every_byte_gives_the_same_rows(ctest_t *test) {
    size_t length = three_answers(test);
    size_t place;
    for (place = 0; place < length; place++) cut_at(test, place);
}

static void t_an_unchanged_list_opens_no_file(ctest_t *test) {
    CHECK(test, collect_kit_start());
    two_files();
    check_run(test, 2, 0, 3);
    CHECK(test, collect_kit_opens() > 0);
    keep();
    check_run(test, 0, 2, 0);
    CHECK_EQ_U64(test, collect_kit_opens(), 0);
    check_run(test, 0, 2, 0);
    CHECK_EQ_STR(test, collect_kit_table(answers), kept);
    collect_kit_answer("/b", "msg_4", 10);
    check_run(test, 1, 1, 1);
    CHECK_EQ_U64(test, counts()->lines, 1);
}

static void check_replaced(ctest_t *test, const char *first, const char *second, uint64_t rows) {
    CHECK(test, collect_kit_start());
    two_files();
    collect_kit_answer("/a", "msg_8", 8);
    check_run(test, 2, 0, 4);
    collect_kit_file("/a", "");
    collect_kit_answer("/a", first, 7);
    if (second != NULL) collect_kit_answer("/a", second, 8);
    if (second != NULL) collect_kit_answer("/a", "msg_8", 8);
    check_run(test, 1, 1, rows);
    CHECK_EQ_U64(test, collect_kit_rows(answers), 4 + rows);
}

static void t_a_replaced_file_is_read_from_the_start(ctest_t *test) {
    check_replaced(test, "msg_4", NULL, 1);
    check_replaced(test, "msg_4", "msg_2", 1);
    check_replaced(test, "msg_4", "msg_5", 2);
    CHECK(test, collect_kit_start());
    two_files();
    check_run(test, 2, 0, 3);
    collect_kit_new_inode("/a");
    check_run(test, 1, 1, 0);
    CHECK_EQ_U64(test, counts()->lines, 2);
    CHECK_EQ_U64(test, counts()->repeats, 2);
}

static void start_later_run(ctest_t *test, const char *answers_left) {
    CHECK(test, collect_kit_start());
    two_files();
    check_run(test, 2, 0, 3);
    if (answers_left == NULL) {
        grow();
        return;
    }
    collect_kit_answer("/a", "msg_4", 10);
    collect_kit_answer("/a", "msg_5", 11);
    collect_kit_answer("/a", "msg_6", 12);
    CHECK(test, collect_kit_put_table(answers, answers_left));
}

static void stop_at(ctest_t *test, uint64_t place, const char *answers_left) {
    simfs_fault_t fault = {SIMFS_FAULT_CRASH, place};
    start_later_run(test, answers_left);
    CHECK(test, simfs_fault(collect_kit_state(), &fault));
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OUTPUT);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    CHECK_EQ_STR(test, collect_kit_table(answers), kept);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    CHECK_EQ_U64(test, collect_kit_opens(), 0);
}

static void check_stops(ctest_t *test, const char *answers_left, uint64_t expected_steps) {
    uint64_t steps;
    uint64_t place;
    start_later_run(test, answers_left);
    steps = simfs_steps(collect_kit_state());
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    CHECK_EQ_U64(test, collect_kit_rows(answers), 6);
    keep();
    steps = simfs_steps(collect_kit_state()) - steps;
    CHECK_EQ_U64(test, steps, expected_steps);
    for (place = 1; place <= steps; place++) stop_at(test, place, answers_left);
}

static void t_a_stop_at_any_step_of_a_later_run_loses_nothing(ctest_t *test) {
    check_stops(test, NULL, 8);
}

static void t_a_stop_after_lost_rows_loses_nothing(ctest_t *test) {
    check_stops(test, "", 12);
}

static void t_lost_and_damaged_marks_end_with_the_full_rows(ctest_t *test) {
    static const char *const damaged[] = {"", "x\n", "answers\t1", "answers\t99999\n"};
    uint32_t index;
    CHECK(test, collect_kit_start());
    two_files();
    check_run(test, 2, 0, 3);
    keep();
    collect_kit_drop_table(marks);
    check_run(test, 2, 0, 0);
    CHECK_EQ_U64(test, counts()->marks_ignored, 0);
    for (index = 0; index < sizeof damaged / sizeof damaged[0]; index++) {
        CHECK(test, collect_kit_put_table(marks, damaged[index]));
        check_run(test, 2, 0, 0);
        CHECK_EQ_U64(test, counts()->marks_ignored, 1);
        CHECK_EQ_STR(test, collect_kit_table(answers), kept);
        check_run(test, 0, 2, 0);
        CHECK_EQ_U64(test, counts()->marks_ignored, 0);
    }
}

static void t_a_shortened_answers_table_is_filled_again(ctest_t *test) {
    size_t length;
    CHECK(test, collect_kit_start());
    two_files();
    check_run(test, 2, 0, 3);
    keep();
    length = strlen(kept);
    kept[length - 1] = '\0';
    CHECK(test, collect_kit_put_table(answers, kept));
    kept[length - 1] = '\n';
    check_run(test, 2, 0, 1);
    CHECK_EQ_U64(test, counts()->marks_ignored, 1);
    CHECK_EQ_STR(test, collect_kit_table(answers), kept);
    collect_kit_drop_table(answers);
    check_run(test, 2, 0, 3);
    CHECK_EQ_STR(test, collect_kit_table(answers), kept);
}

static void t_a_file_that_left_the_list_loses_its_mark(ctest_t *test) {
    CHECK(test, collect_kit_start());
    two_files();
    check_run(test, 2, 0, 3);
    collect_kit_list_only(1);
    check_run(test, 0, 1, 0);
    CHECK_EQ_U64(test, collect_kit_rows(marks), 2);
    CHECK_EQ_U64(test, collect_kit_rows(answers), 3);
    collect_kit_list_only(2);
    check_run(test, 1, 1, 0);
}

static void t_an_unreadable_file_gets_no_mark(ctest_t *test) {
    CHECK(test, collect_kit_start());
    two_files();
    collect_kit_file("/a", NULL);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_SOURCE);
    CHECK_EQ_U64(test, collect_kit_rows(marks), 2);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_SOURCE);
    CHECK_EQ_U64(test, counts()->unreadable, 1);
    CHECK_EQ_U64(test, counts()->unchanged, 1);
    collect_kit_file("/a", "");
    collect_kit_answer("/a", "msg_1", 7);
    check_run(test, 1, 1, 1);
}

static void t_marks_without_room_are_told_and_the_rows_stand(ctest_t *test) {
    CHECK(test, collect_kit_start());
    collect_kit_now()->marks_new.capacity = 40;
    two_files();
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_FULL);
    CHECK_EQ_U64(test, collect_kit_rows(answers), 3);
    CHECK_EQ_STR(test, collect_kit_table(marks), "no such table");
}

static void t_a_full_set_leaves_the_marks_as_they_were(ctest_t *test) {
    CHECK(test, collect_kit_start());
    collect_kit_now()->seen.capacity = 3;
    two_files();
    check_run(test, 2, 0, 3);
    collect_kit_answer("/a", "msg_4", 10);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_FULL);
    CHECK_EQ_U64(test, collect_kit_rows(marks), 3);
    collect_kit_now()->seen.capacity = COLLECT_KIT_IDS;
    check_run(test, 1, 1, 1);
}

CTEST_SUITE("usage_collect_marks",
            {"a_last_line_cut_at_every_byte_gives_the_same_rows", t_a_last_line_cut_at_every_byte_gives_the_same_rows},
            {"an_unchanged_list_opens_no_file", t_an_unchanged_list_opens_no_file},
            {"a_replaced_file_is_read_from_the_start", t_a_replaced_file_is_read_from_the_start},
            {"a_stop_at_any_step_of_a_later_run_loses_nothing", t_a_stop_at_any_step_of_a_later_run_loses_nothing},
            {"a_stop_after_lost_rows_loses_nothing", t_a_stop_after_lost_rows_loses_nothing},
            {"lost_and_damaged_marks_end_with_the_full_rows", t_lost_and_damaged_marks_end_with_the_full_rows},
            {"a_shortened_answers_table_is_filled_again", t_a_shortened_answers_table_is_filled_again},
            {"a_file_that_left_the_list_loses_its_mark", t_a_file_that_left_the_list_loses_its_mark},
            {"an_unreadable_file_gets_no_mark", t_an_unreadable_file_gets_no_mark},
            {"marks_without_room_are_told_and_the_rows_stand", t_marks_without_room_are_told_and_the_rows_stand},
            {"a_full_set_leaves_the_marks_as_they_were", t_a_full_set_leaves_the_marks_as_they_were})
