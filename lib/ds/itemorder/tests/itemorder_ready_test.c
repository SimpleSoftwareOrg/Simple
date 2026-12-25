#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/itemorder/itemorder.h"
#include "lib/ds/itemorder/tests/itemorder_kit.h"

enum { ROOT = 0, SECOND, THIRD, FOURTH, FIFTH, OTHER_ROOT, ROWS };

static itemorder_row g_rows[ROWS];
static bool g_taken[ROWS];

static uint64_t next_of(uint32_t count) {
    return itemorder_kit_next(g_rows, count, g_taken);
}

static uint64_t early_of(uint64_t tree) {
    const itemorder_row *row = itemorder_early(g_rows, ROWS, tree);
    return row == NULL ? 0 : row->number;
}

static void fill_parts(void) {
    for (uint32_t index = 0; index < ROWS; index++) {
        g_rows[index] = itemorder_kit_part(index + 1u);
        g_taken[index] = false;
    }
}

static void fill_unread_tree(void) {
    fill_parts();
    for (uint32_t index = 0; index < ROWS; index++) g_rows[index].design_read = false;
    g_rows[ROOT].last_level = false;
    g_rows[ROOT].open_children = 4;
    g_rows[SECOND].risk = ITEMORDER_RISK_LOW;
    g_rows[SECOND].agent_level = ITEMORDER_NOW;
    g_rows[THIRD].risk = ITEMORDER_RISK_HIGH;
    g_rows[FIFTH].risk = ITEMORDER_RISK_HIGH;
    g_rows[FIFTH].agent_level = ITEMORDER_NOW;
    g_rows[FIFTH].last_level = false;
    g_rows[FIFTH].open_children = 1;
    g_rows[OTHER_ROOT].tree = OTHER_ROOT + 1;
    g_rows[OTHER_ROOT].risk = ITEMORDER_RISK_HIGH;
}

static void t_a_plain_row_is_ready(ctest_t *test) {
    itemorder_row row = itemorder_kit_row(1);
    itemorder_row part = itemorder_kit_part(2);
    CHECK_EQ_U64(test, itemorder_ready(&row), ITEMORDER_READY);
    CHECK_EQ_U64(test, itemorder_ready(&part), ITEMORDER_READY);
}

static void t_the_first_reason_counts(ctest_t *test) {
    itemorder_row row = itemorder_kit_part(0);
    row.waits_for_person = true;
    row.waits_for_item = true;
    row.folders_held = true;
    row.open_children = 1;
    row.design_read = false;
    CHECK_EQ_U64(test, itemorder_ready(&row), ITEMORDER_NO_ITEM);
    row.number = 2;
    CHECK_EQ_U64(test, itemorder_ready(&row), ITEMORDER_WAITS_FOR_PERSON);
    row.waits_for_person = false;
    CHECK_EQ_U64(test, itemorder_ready(&row), ITEMORDER_WAITS_FOR_ITEM);
    row.waits_for_item = false;
    CHECK_EQ_U64(test, itemorder_ready(&row), ITEMORDER_FOLDERS_HELD);
    row.folders_held = false;
    CHECK_EQ_U64(test, itemorder_ready(&row), ITEMORDER_CHILDREN_OPEN);
    row.open_children = 0;
    CHECK_EQ_U64(test, itemorder_ready(&row), ITEMORDER_DESIGN_UNREAD);
    row.design_read = true;
    CHECK_EQ_U64(test, itemorder_ready(&row), ITEMORDER_READY);
}

static void t_children_and_critics_hold_only_building(ctest_t *test) {
    itemorder_row row = itemorder_kit_row(2);
    row.open_children = 3;
    row.design_read = false;
    CHECK_EQ_U64(test, itemorder_ready(&row), ITEMORDER_READY);
    row.stage = ITEMORDER_BUILDING;
    CHECK_EQ_U64(test, itemorder_ready(&row), ITEMORDER_CHILDREN_OPEN);
    row.stage = (itemorder_stage)7;
    CHECK_EQ_U64(test, itemorder_ready(&row), ITEMORDER_CHILDREN_OPEN);
}

static void t_r6_the_last_level_comes_first(ctest_t *test) {
    fill_parts();
    g_rows[ROOT].last_level = false;
    g_rows[ROOT].open_children = 2;
    g_rows[ROOT].person_level = ITEMORDER_NOW;
    CHECK_EQ_U64(test, next_of(3), 2);
    g_taken[SECOND] = true;
    CHECK_EQ_U64(test, next_of(3), 3);
    g_taken[THIRD] = true;
    CHECK_EQ_U64(test, next_of(3), 0);
    g_rows[ROOT].open_children = 0;
    CHECK_EQ_U64(test, next_of(1), 1);
}

static void t_one_risky_part_may_start_early(ctest_t *test) {
    fill_unread_tree();
    CHECK_EQ_U64(test, next_of(ROWS), 0);
    CHECK_EQ_U64(test, early_of(1), 3);
    CHECK_EQ_U64(test, early_of(OTHER_ROOT + 1), 0);
    CHECK_EQ_U64(test, early_of(9), 0);
    g_rows[THIRD].early = true;
    CHECK_EQ_U64(test, next_of(ROWS), 3);
    g_taken[THIRD] = true;
    CHECK_EQ_U64(test, next_of(ROWS), 0);
}

static void t_the_early_part_is_chosen_once(ctest_t *test) {
    fill_unread_tree();
    g_rows[THIRD].early = true;
    g_rows[FOURTH].risk = ITEMORDER_RISK_HIGH;
    g_rows[FOURTH].person_level = ITEMORDER_NOW;
    CHECK_EQ_U64(test, early_of(1), 3);
    g_rows[THIRD].early = false;
    CHECK_EQ_U64(test, early_of(1), 4);
}

static void t_an_early_part_that_waits_is_not_replaced(ctest_t *test) {
    fill_unread_tree();
    g_rows[THIRD].waits_for_person = true;
    CHECK_EQ_U64(test, early_of(1), 3);
    g_rows[THIRD].early = true;
    CHECK_EQ_U64(test, next_of(ROWS), 0);
}

static void t_an_empty_row_is_no_part(ctest_t *test) {
    fill_unread_tree();
    g_rows[FOURTH].number = 0;
    g_rows[FOURTH].risk = ITEMORDER_RISK_HIGH;
    g_rows[FOURTH].person_level = ITEMORDER_NOW;
    CHECK_EQ_U64(test, early_of(1), 3);
}

static void t_after_the_critics_all_may_start(ctest_t *test) {
    fill_unread_tree();
    for (uint32_t index = 0; index < ROWS; index++) g_rows[index].design_read = true;
    g_rows[THIRD].early = true;
    g_rows[FOURTH].risk = ITEMORDER_RISK_HIGH;
    g_rows[FOURTH].person_level = ITEMORDER_NOW;
    g_taken[THIRD] = true;
    CHECK_EQ_U64(test, next_of(OTHER_ROOT), 2);
    g_taken[SECOND] = true;
    CHECK_EQ_U64(test, next_of(OTHER_ROOT), 4);
    g_taken[FOURTH] = true;
    CHECK_EQ_U64(test, next_of(OTHER_ROOT), 0);
}

static void t_unknown_risk_stands_between(ctest_t *test) {
    static itemorder_row rows[2];
    rows[0] = itemorder_kit_part(2);
    rows[1] = itemorder_kit_part(4);
    rows[0].risk = ITEMORDER_RISK_LOW;
    CHECK(test, itemorder_early(rows, 2, 1) == &rows[1]);
    rows[1].risk = (itemorder_risk)9;
    CHECK(test, itemorder_early(rows, 2, 1) == &rows[1]);
    rows[1].risk = ITEMORDER_RISK_LOW;
    CHECK(test, itemorder_early(rows, 2, 1) == &rows[0]);
    rows[0].risk = ITEMORDER_RISK_UNKNOWN;
    rows[1].risk = ITEMORDER_RISK_HIGH;
    CHECK(test, itemorder_early(rows, 2, 1) == &rows[1]);
}

CTEST_SUITE("itemorder_ready",
            {"a_plain_row_is_ready", t_a_plain_row_is_ready},
            {"the_first_reason_counts", t_the_first_reason_counts},
            {"children_and_critics_hold_only_building", t_children_and_critics_hold_only_building},
            {"r6_the_last_level_comes_first", t_r6_the_last_level_comes_first},
            {"one_risky_part_may_start_early", t_one_risky_part_may_start_early},
            {"the_early_part_is_chosen_once", t_the_early_part_is_chosen_once},
            {"an_early_part_that_waits_is_not_replaced", t_an_early_part_that_waits_is_not_replaced},
            {"an_empty_row_is_no_part", t_an_empty_row_is_no_part},
            {"after_the_critics_all_may_start", t_after_the_critics_all_may_start},
            {"unknown_risk_stands_between", t_unknown_risk_stands_between})
