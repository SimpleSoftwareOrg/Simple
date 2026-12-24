#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/landbook/landbook.h"

enum { ROWS = 64, SICK = 31, WELL = 0, THIRD = 5 };

static landbook_row g_rows[ROWS];
static uint32_t g_number;

static void begin(void) {
    memset(g_rows, 0, sizeof g_rows);
    g_number = 0;
}

static void say(uint32_t check, uint64_t tree, uint32_t machine, landbook_said said) {
    landbook_run run = {.key = {tree, check}, .number = g_number, .machine = machine, .said = said};
    g_number++;
    (void)landbook_add(g_rows, ROWS, &run);
}

static void contradict(uint32_t check, uint64_t tree, uint32_t machine, uint32_t other) {
    say(check, tree, machine, LANDBOOK_RED);
    say(check, tree, other, LANDBOOK_GREEN);
}

static uint32_t doubts(uint32_t machine) {
    return landbook_doubts(g_rows, ROWS, machine);
}

static void t_one_check_on_two_trees_counts_once(ctest_t *test) {
    begin();
    contradict(1, 10, SICK, WELL);
    contradict(1, 11, SICK, WELL);
    CHECK_EQ_U64(test, doubts(SICK), 1);
    CHECK_EQ_U64(test, doubts(WELL), 0);
}

static void t_three_checks_count_three(ctest_t *test) {
    begin();
    contradict(1, 10, SICK, WELL);
    contradict(2, 10, SICK, THIRD);
    contradict(3, 10, SICK, WELL);
    CHECK_EQ_U64(test, doubts(SICK), 3);
    CHECK_EQ_U64(test, doubts(SICK + 1), 0);
}

static void t_a_red_that_nobody_contradicted_counts_zero(ctest_t *test) {
    begin();
    say(1, 10, SICK, LANDBOOK_RED);
    say(1, 11, WELL, LANDBOOK_GREEN);
    say(2, 10, WELL, LANDBOOK_GREEN);
    CHECK_EQ_U64(test, doubts(SICK), 0);
}

static void t_red_and_green_of_the_same_machine_count_zero(ctest_t *test) {
    begin();
    contradict(1, 10, SICK, SICK);
    CHECK_EQ_U64(test, doubts(SICK), 0);
    say(1, 10, WELL, LANDBOOK_GREEN);
    CHECK_EQ_U64(test, doubts(SICK), 1);
}

static void t_a_second_contradicted_machine_clears_both(ctest_t *test) {
    begin();
    contradict(1, 10, SICK, WELL);
    contradict(1, 11, THIRD, WELL);
    CHECK_EQ_U64(test, doubts(SICK), 0);
    CHECK_EQ_U64(test, doubts(THIRD), 0);
    begin();
    contradict(1, 10, SICK, WELL);
    say(1, 10, THIRD, LANDBOOK_RED);
    CHECK_EQ_U64(test, doubts(SICK), 0);
    CHECK_EQ_U64(test, doubts(THIRD), 0);
}

static void t_a_second_red_machine_without_a_green_clears_nobody(ctest_t *test) {
    begin();
    contradict(1, 10, SICK, WELL);
    say(1, 11, THIRD, LANDBOOK_RED);
    CHECK_EQ_U64(test, doubts(SICK), 1);
    CHECK_EQ_U64(test, doubts(THIRD), 0);
}

CTEST_SUITE("landbook_doubts",
            {"one_check_on_two_trees_counts_once", t_one_check_on_two_trees_counts_once},
            {"three_checks_count_three", t_three_checks_count_three},
            {"a_red_that_nobody_contradicted_counts_zero", t_a_red_that_nobody_contradicted_counts_zero},
            {"red_and_green_of_the_same_machine_count_zero", t_red_and_green_of_the_same_machine_count_zero},
            {"a_second_contradicted_machine_clears_both", t_a_second_contradicted_machine_clears_both},
            {"a_second_red_machine_without_a_green_clears_nobody", t_a_second_red_machine_without_a_green_clears_nobody})
