#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/tests/itembook_kit.h"

enum { SMALL = 3, WAITERS = 128, OTHERS = 64, BRANCH = 100 };

_Static_assert(WAITERS * OTHERS == ITEMBOOK_PAIRS_MOST, "each waiter waits for each other one");

static itembook_state g_state;
static itembook_row g_rows[ITEMBOOK_ROWS_MOST + 1];
static itembook_item g_item;

static void refused(ctest_t *test, itembook_rc answer, itembook_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK(test, itembook_kit_unchanged());
}

static uint32_t open_many(uint64_t first, uint32_t count, uint64_t parent) {
    uint32_t opened = 0;
    for (uint32_t index = 0; index < count; index++) opened += itembook_kit_open(first + index, parent) == ITEMBOOK_APPLIED ? 1u : 0u;
    return opened;
}

static void t_4096_items_are_open_and_no_more(ctest_t *test) {
    (void)itembook_kit_begin(KIT_ROWS);
    CHECK_EQ_U64(test, open_many(1, ITEMBOOK_OPEN_MOST, 0), ITEMBOOK_OPEN_MOST);
    itembook_kit_remember();
    refused(test, itembook_kit_open(ITEMBOOK_OPEN_MOST + 1, 0), ITEMBOOK_OPEN_FULL);
    (void)itembook_kit_close(1);
    CHECK_EQ_U64(test, itembook_kit_state_open(), ITEMBOOK_OPEN_MOST - 1);
    CHECK_EQ_U64(test, itembook_kit_open(ITEMBOOK_OPEN_MOST + 1, 0), ITEMBOOK_APPLIED);
}

static void t_closed_items_need_rows_too(ctest_t *test) {
    (void)itembook_kit_begin(SMALL);
    CHECK_EQ_U64(test, open_many(1, SMALL, 0), SMALL);
    (void)itembook_kit_close(2);
    itembook_kit_remember();
    refused(test, itembook_kit_open(SMALL + 1, 0), ITEMBOOK_ROWS_FULL);
    (void)itembook_kit_begin(0);
    itembook_kit_remember();
    refused(test, itembook_kit_open(1, 0), ITEMBOOK_ROWS_FULL);
}

static void t_rows_above_32768_are_not_used(ctest_t *test) {
    const itembook book = {.state = &g_state, .rows = g_rows, .capacity = ITEMBOOK_ROWS_MOST + 1};
    g_item = (itembook_item){.kind = ITEMBOOK_PART, .origin = ITEMBOOK_OWNER};
    for (uint64_t seq = 1; seq <= ITEMBOOK_ROWS_MOST; seq++) {
        g_item.key.seq = seq;
        (void)itembook_opened(&book, &g_item);
        (void)itembook_closed(&book, &(itembook_close){.item = g_item.key, .how = ITEMBOOK_DONE});
    }
    CHECK_EQ_U64(test, g_rows[ITEMBOOK_ROWS_MOST - 1].item.key.seq, ITEMBOOK_ROWS_MOST);
    g_item.key.seq = ITEMBOOK_ROWS_MOST + 1;
    CHECK_EQ_U64(test, itembook_opened(&book, &g_item).rc, ITEMBOOK_ROWS_FULL);
}

static void t_an_item_has_32_children(ctest_t *test) {
    (void)itembook_kit_begin(KIT_FEW);
    (void)itembook_kit_open(1, 0);
    CHECK_EQ_U64(test, open_many(2, ITEMBOOK_CHILDREN_MOST, 1), ITEMBOOK_CHILDREN_MOST);
    (void)itembook_kit_close(2);
    itembook_kit_remember();
    refused(test, itembook_kit_open(BRANCH, 1), ITEMBOOK_CHILDREN_FULL);
    CHECK_EQ_U64(test, itembook_kit_open(BRANCH, 3), ITEMBOOK_APPLIED);
}

static void t_a_tree_has_6_levels(ctest_t *test) {
    (void)itembook_kit_begin(KIT_FEW);
    for (uint64_t seq = 1; seq <= ITEMBOOK_LEVELS_MOST; seq++) CHECK_EQ_U64(test, itembook_kit_open(seq, seq - 1), ITEMBOOK_APPLIED);
    itembook_kit_remember();
    refused(test, itembook_kit_open(BRANCH, ITEMBOOK_LEVELS_MOST), ITEMBOOK_TOO_DEEP);
    CHECK_EQ_U64(test, itembook_kit_open(BRANCH, ITEMBOOK_LEVELS_MOST - 1), ITEMBOOK_APPLIED);
}

static void t_64_items_stand_below_a_root(ctest_t *test) {
    (void)itembook_kit_begin(KIT_FEW);
    (void)itembook_kit_open(1, 0);
    CHECK_EQ_U64(test, open_many(2, ITEMBOOK_CHILDREN_MOST, 1), ITEMBOOK_CHILDREN_MOST);
    CHECK_EQ_U64(test, open_many(BRANCH, ITEMBOOK_CHILDREN_MOST, 2), ITEMBOOK_CHILDREN_MOST);
    CHECK_EQ_U64(test, itembook_kit_row(1)->below, ITEMBOOK_BELOW_MOST);
    (void)itembook_kit_close(3);
    itembook_kit_remember();
    refused(test, itembook_kit_open(KIT_FEW, 4), ITEMBOOK_TREE_FULL);
    CHECK_EQ_U64(test, itembook_kit_open(KIT_FEW, 0), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_open(KIT_FEW + 1, KIT_FEW), ITEMBOOK_APPLIED);
}

static void t_8192_pairs_wait_and_no_more(ctest_t *test) {
    uint32_t added = 0;
    (void)itembook_kit_begin(KIT_FEW);
    open_many(1, WAITERS + OTHERS + 1, 0);
    for (uint64_t pair = 0; pair < ITEMBOOK_PAIRS_MOST; pair++) {
        added += itembook_kit_wait(pair / OTHERS + 1, WAITERS + 1 + pair % OTHERS) == ITEMBOOK_APPLIED ? 1u : 0u;
    }
    CHECK_EQ_U64(test, added, ITEMBOOK_PAIRS_MOST);
    itembook_kit_remember();
    refused(test, itembook_kit_wait(WAITERS + OTHERS + 1, 1), ITEMBOOK_PAIRS_FULL);
    CHECK_EQ_U64(test, itembook_kit_wait_why(WAITERS, WAITERS + OTHERS, ITEMBOOK_WHY_MOST), ITEMBOOK_APPLIED);
    (void)itembook_kit_free(WAITERS, WAITERS + 1);
    CHECK_EQ_U64(test, itembook_kit_wait(WAITERS + OTHERS + 1, 1), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_state_pairs(), ITEMBOOK_PAIRS_MOST);
}

CTEST_SUITE("itembook_limits",
            {"4096_items_are_open_and_no_more", t_4096_items_are_open_and_no_more},
            {"closed_items_need_rows_too", t_closed_items_need_rows_too},
            {"rows_above_32768_are_not_used", t_rows_above_32768_are_not_used},
            {"an_item_has_32_children", t_an_item_has_32_children},
            {"a_tree_has_6_levels", t_a_tree_has_6_levels},
            {"64_items_stand_below_a_root", t_64_items_stand_below_a_root},
            {"8192_pairs_wait_and_no_more", t_8192_pairs_wait_and_no_more})
