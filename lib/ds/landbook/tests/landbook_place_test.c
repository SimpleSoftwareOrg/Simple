#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/landbook/landbook.h"

enum { WIDE = 1024, CHECK_OF_ALL = 1, OTHER_CHECK = 2, OTHER_TREES = 99 };

static const landbook_key wanted = {5, CHECK_OF_ALL};
static landbook_row g_rows[WIDE];

static void fill_with_others(void) {
    for (uint32_t index = 0; index < WIDE; index++) {
        g_rows[index] = (landbook_row){.tree = index, .check = OTHER_CHECK, .newest = index + 1u, .green_machines = 1};
    }
}

static landbook_rc red(uint32_t capacity, uint64_t tree, uint32_t number) {
    landbook_run run = {.key = {tree, CHECK_OF_ALL}, .number = number, .machine = 1, .said = LANDBOOK_RED};
    return landbook_add(g_rows, capacity, &run);
}

static void t_only_eight_slots_of_a_wide_book_can_take_a_key(ctest_t *test) {
    uint32_t takers = 0;
    for (uint32_t index = 0; index < WIDE; index++) {
        fill_with_others();
        g_rows[index] = (landbook_row){0};
        if (red(WIDE, wanted.tree, 1) == LANDBOOK_ADDED) takers++;
    }
    CHECK_EQ_U64(test, takers, LANDBOOK_SLOTS);
}

static void t_only_eight_slots_of_a_wide_book_are_looked_at(ctest_t *test) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < WIDE; index++) {
        fill_with_others();
        g_rows[index] = (landbook_row){.tree = wanted.tree, .check = wanted.check, .newest = 1, .green_machines = 1};
        if (landbook_look(g_rows, WIDE, &wanted).green) found++;
    }
    CHECK_EQ_U64(test, found, LANDBOOK_SLOTS);
}

static void t_no_row_goes_while_a_slot_is_free(ctest_t *test) {
    for (uint64_t tree = 1; tree <= OTHER_TREES; tree++) {
        memset(g_rows, 0, sizeof g_rows);
        CHECK_EQ_U64(test, red(LANDBOOK_SLOTS, 0, 0), LANDBOOK_ADDED);
        CHECK_EQ_U64(test, red(LANDBOOK_SLOTS, tree, 1), LANDBOOK_ADDED);
        CHECK_EQ_U64(test, landbook_look(g_rows, LANDBOOK_SLOTS, &(landbook_key){0, CHECK_OF_ALL}).reds, 1);
    }
}

CTEST_SUITE("landbook_place",
            {"only_eight_slots_of_a_wide_book_can_take_a_key", t_only_eight_slots_of_a_wide_book_can_take_a_key},
            {"only_eight_slots_of_a_wide_book_are_looked_at", t_only_eight_slots_of_a_wide_book_are_looked_at},
            {"no_row_goes_while_a_slot_is_free", t_no_row_goes_while_a_slot_is_free})
