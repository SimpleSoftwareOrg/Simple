#include "lib/ds/landbook/landbook.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"

enum { ROWS = LANDBOOK_SLOTS, CHECK_A = 7, CHECK_B = 8, TREE = 1000, OTHER_TREE = 1001 };

static landbook_row g_rows[ROWS];
static landbook_row g_before[ROWS];

static void begin(void) {
    memset(g_rows, 0, sizeof g_rows);
}

static landbook_rc say(uint64_t tree, uint32_t number, uint32_t machine, landbook_said said) {
    landbook_run run = {.key = {tree, CHECK_A}, .number = number, .machine = machine, .said = said};
    return landbook_add(g_rows, ROWS, &run);
}

static landbook_rc red(uint32_t number, uint32_t machine) {
    return say(TREE, number, machine, LANDBOOK_RED);
}

static landbook_rc green(uint32_t number, uint32_t machine) {
    return say(TREE, number, machine, LANDBOOK_GREEN);
}

static void holds(ctest_t *test, uint64_t tree, landbook_seen wanted) {
    landbook_key key = {tree, CHECK_A};
    landbook_seen seen = landbook_look(g_rows, ROWS, &key);
    CHECK_EQ_U64(test, seen.reds, wanted.reds);
    CHECK_EQ_U64(test, seen.red_machines, wanted.red_machines);
    CHECK(test, seen.green == wanted.green);
}

static void t_the_same_run_three_times_counts_once(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, red(4, 1), LANDBOOK_ADDED);
    CHECK_EQ_U64(test, red(9, 1), LANDBOOK_ADDED);
    CHECK_EQ_U64(test, red(4, 1), LANDBOOK_SEEN);
    CHECK_EQ_U64(test, red(4, 1), LANDBOOK_SEEN);
    CHECK_EQ_U64(test, red(9, 1), LANDBOOK_SEEN);
    holds(test, TREE, (landbook_seen){2, 1, false});
}

static void t_the_same_green_three_times_counts_once(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, green(4, 1), LANDBOOK_ADDED);
    CHECK_EQ_U64(test, green(4, 1), LANDBOOK_SEEN);
    CHECK_EQ_U64(test, red(9, 2), LANDBOOK_ADDED);
    CHECK_EQ_U64(test, green(4, 1), LANDBOOK_SEEN);
    CHECK_EQ_U64(test, green(3, 2), LANDBOOK_ADDED);
    holds(test, TREE, (landbook_seen){1, 1, true});
}

static void t_a_run_that_arrives_late_counts(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, red(9, 1), LANDBOOK_ADDED);
    CHECK_EQ_U64(test, red(0, 2), LANDBOOK_ADDED);
    holds(test, TREE, (landbook_seen){2, 2, false});
}

static void t_a_failed_machine_is_neither_red_nor_green(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, say(TREE, 1, 1, LANDBOOK_MACHINE_FAILED), LANDBOOK_SEEN);
    holds(test, TREE, (landbook_seen){0, 0, false});
    CHECK_EQ_U64(test, red(2, 1), LANDBOOK_ADDED);
    memcpy(g_before, g_rows, sizeof g_before);
    CHECK_EQ_U64(test, say(TREE, 3, 2, LANDBOOK_MACHINE_FAILED), LANDBOOK_SEEN);
    CHECK_EQ_MEM(test, g_rows, sizeof g_rows, g_before, sizeof g_before);
}

static void t_a_result_for_another_key_changes_nothing_here(ctest_t *test) {
    landbook_run other_check = {.key = {TREE, CHECK_B}, .number = 3, .machine = 3, .said = LANDBOOK_GREEN};
    begin();
    CHECK_EQ_U64(test, red(1, 1), LANDBOOK_ADDED);
    CHECK_EQ_U64(test, say(OTHER_TREE, 2, 2, LANDBOOK_GREEN), LANDBOOK_ADDED);
    CHECK_EQ_U64(test, landbook_add(g_rows, ROWS, &other_check), LANDBOOK_ADDED);
    holds(test, TREE, (landbook_seen){1, 1, false});
    holds(test, OTHER_TREE, (landbook_seen){0, 0, true});
    holds(test, OTHER_TREE + 1, (landbook_seen){0, 0, false});
}

static void t_a_green_after_eight_reds_is_kept(ctest_t *test) {
    begin();
    for (uint32_t number = 1; number <= LANDBOOK_REDS; number++) CHECK_EQ_U64(test, red(number, number % 3), LANDBOOK_ADDED);
    memcpy(g_before, g_rows, sizeof g_before);
    CHECK_EQ_U64(test, red(9, 5), LANDBOOK_FULL);
    CHECK_EQ_MEM(test, g_rows, sizeof g_rows, g_before, sizeof g_before);
    CHECK_EQ_U64(test, red(8, 2), LANDBOOK_SEEN);
    holds(test, TREE, (landbook_seen){8, 3, false});
    CHECK_EQ_U64(test, green(10, 0), LANDBOOK_ADDED);
    holds(test, TREE, (landbook_seen){8, 3, true});
}

static void t_red_and_green_under_one_key_is_unsteady(ctest_t *test) {
    begin();
    red(1, 1);
    CHECK(test, !landbook_unsteady(g_rows, ROWS, CHECK_A));
    say(OTHER_TREE, 2, 1, LANDBOOK_GREEN);
    CHECK(test, !landbook_unsteady(g_rows, ROWS, CHECK_A));
    green(3, 1);
    CHECK(test, landbook_unsteady(g_rows, ROWS, CHECK_A));
    CHECK(test, !landbook_unsteady(g_rows, ROWS, CHECK_B));
}

static uint32_t rows_with(uint64_t tree) {
    landbook_seen seen = landbook_look(g_rows, ROWS, &(landbook_key){tree, CHECK_A});
    return seen.reds + (seen.green ? 1u : 0u);
}

static void t_the_row_with_the_smallest_newest_run_goes(ctest_t *test) {
    static const uint32_t numbers[ROWS] = {10, 60, 20, 70, 21, 40, 80, 50};
    begin();
    for (uint32_t tree = 0; tree < ROWS; tree++) {
        CHECK_EQ_U64(test, say(tree, numbers[tree], 1, LANDBOOK_RED), LANDBOOK_ADDED);
    }
    CHECK_EQ_U64(test, say(0, 90, 1, LANDBOOK_GREEN), LANDBOOK_ADDED);
    CHECK_EQ_U64(test, say(1, 5, 2, LANDBOOK_RED), LANDBOOK_ADDED);
    CHECK_EQ_U64(test, say(100, 91, 1, LANDBOOK_GREEN), LANDBOOK_PUSHED_OUT);
    CHECK_EQ_U64(test, rows_with(2), 0);
    CHECK_EQ_U64(test, rows_with(0), 2);
    CHECK_EQ_U64(test, rows_with(1), 2);
    for (uint32_t tree = 3; tree < ROWS; tree++) CHECK_EQ_U64(test, rows_with(tree), 1);
    CHECK_EQ_U64(test, say(101, 92, 1, LANDBOOK_RED), LANDBOOK_PUSHED_OUT);
    CHECK_EQ_U64(test, rows_with(4), 0);
    CHECK_EQ_U64(test, rows_with(100), 1);
    CHECK_EQ_U64(test, rows_with(101), 1);
}

static void t_what_has_no_place_is_not_kept(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, landbook_add(g_rows, 0, &(landbook_run){{TREE, CHECK_A}, 1, 1, LANDBOOK_RED}), LANDBOOK_FULL);
    CHECK_EQ_U64(test, red(1, LANDBOOK_MACHINES), LANDBOOK_FULL);
    holds(test, TREE, (landbook_seen){0, 0, false});
    CHECK_EQ_U64(test, red(1, LANDBOOK_MACHINES - 1), LANDBOOK_ADDED);
    CHECK_EQ_U64(test, landbook_look(g_rows, 0, &(landbook_key){TREE, CHECK_A}).reds, 0);
}

CTEST_SUITE("landbook",
            {"the_same_run_three_times_counts_once", t_the_same_run_three_times_counts_once},
            {"the_same_green_three_times_counts_once", t_the_same_green_three_times_counts_once},
            {"a_run_that_arrives_late_counts", t_a_run_that_arrives_late_counts},
            {"a_failed_machine_is_neither_red_nor_green", t_a_failed_machine_is_neither_red_nor_green},
            {"a_result_for_another_key_changes_nothing_here", t_a_result_for_another_key_changes_nothing_here},
            {"a_green_after_eight_reds_is_kept", t_a_green_after_eight_reds_is_kept},
            {"red_and_green_under_one_key_is_unsteady", t_red_and_green_under_one_key_is_unsteady},
            {"the_row_with_the_smallest_newest_run_goes", t_the_row_with_the_smallest_newest_run_goes},
            {"what_has_no_place_is_not_kept", t_what_has_no_place_is_not_kept})
