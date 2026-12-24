#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/tests/itembook_kit.h"

enum { SECOND_MS = 1000, EARLY = 400, LATE = 9000, CAUSE = 5, SMALL = 4 };

static const uint64_t week_ms = 604800000u;

static void open_tree(void) {
    kit_open(1, 0);
    kit_open(2, 1);
    kit_open(3, 1);
    kit_open(4, 2);
}

static void close_tree(void) {
    kit_close_at(4, EARLY);
    kit_close_at(2, EARLY);
    kit_close_at(3, EARLY);
    kit_close_at(1, KIT_TIME);
}

static void t_a_tree_leaves_as_a_whole_after_seven_days(ctest_t *test) {
    const itembook *book = kit_begin(KIT_FEW);
    open_tree();
    close_tree();
    kit_remember();
    CHECK_EQ_U64(test, itembook_sweep(book, KIT_TIME + week_ms - SECOND_MS), 0);
    CHECK_EQ_U64(test, itembook_sweep(book, KIT_TIME + week_ms), 0);
    CHECK(test, kit_unchanged());
    CHECK_EQ_U64(test, itembook_sweep(book, KIT_TIME + week_ms + 1u), 4);
    for (uint64_t seq = 1; seq <= 4; seq++) CHECK(test, kit_row(seq) == NULL);
}

static void t_a_tree_with_an_open_part_stays(ctest_t *test) {
    const itembook *book = kit_begin(KIT_FEW);
    open_tree();
    kit_close(4);
    kit_close(2);
    kit_remember();
    CHECK_EQ_U64(test, itembook_sweep(book, UINT64_MAX), 0);
    kit_close(3);
    kit_remember();
    CHECK_EQ_U64(test, itembook_sweep(book, UINT64_MAX), 0);
    CHECK(test, kit_unchanged());
    kit_close(1);
    CHECK_EQ_U64(test, itembook_sweep(book, UINT64_MAX), 4);
}

static void t_the_latest_close_in_the_tree_counts(ctest_t *test) {
    const itembook *book = kit_begin(KIT_FEW);
    kit_open(1, 0);
    kit_open(2, 1);
    kit_open(3, 2);
    kit_close_at(3, LATE);
    kit_close_at(2, KIT_TIME);
    kit_close_at(1, KIT_TIME);
    CHECK_EQ_U64(test, itembook_sweep(book, LATE + week_ms), 0);
    CHECK_EQ_U64(test, itembook_sweep(book, LATE + week_ms + 1u), 3);
}

static void t_a_time_before_the_close_takes_nothing(ctest_t *test) {
    const itembook *book = kit_begin(KIT_FEW);
    kit_open(1, 0);
    kit_close(1);
    CHECK_EQ_U64(test, itembook_sweep(book, 0), 0);
    CHECK_EQ_U64(test, itembook_sweep(book, KIT_TIME - 1), 0);
}

static void t_an_emptied_book_is_all_zero(ctest_t *test) {
    const itembook *book = kit_begin(KIT_FEW);
    itembook_item item = kit_item(9, 0);
    item.cause = CAUSE;
    open_tree();
    kit_enter(&item);
    kit_wait(4, 3);
    kit_wait(4, 9);
    kit_wait(3, 9);
    kit_free(4, 9);
    close_tree();
    kit_close(9);
    CHECK_EQ_U64(test, itembook_sweep(book, UINT64_MAX), 5);
    CHECK(test, kit_all_zero());
}

static void t_the_neighbours_stay_and_the_rows_are_used_again(ctest_t *test) {
    const itembook *book = kit_begin(SMALL);
    kit_open(10, 0);
    kit_open(1, 0);
    kit_open(11, 10);
    kit_open(2, 1);
    kit_close(2);
    kit_close(1);
    CHECK_EQ_U64(test, itembook_sweep(book, UINT64_MAX), 2);
    CHECK_EQ_U64(test, kit_row(10)->children, 1);
    CHECK(test, kit_row(11) != NULL);
    CHECK_EQ_U64(test, kit_open(12, 11), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_open(13, 0), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_open(14, 0), ITEMBOOK_ROWS_FULL);
}

CTEST_SUITE("itembook_sweep",
            {"a_tree_leaves_as_a_whole_after_seven_days", t_a_tree_leaves_as_a_whole_after_seven_days},
            {"a_tree_with_an_open_part_stays", t_a_tree_with_an_open_part_stays},
            {"the_latest_close_in_the_tree_counts", t_the_latest_close_in_the_tree_counts},
            {"a_time_before_the_close_takes_nothing", t_a_time_before_the_close_takes_nothing},
            {"an_emptied_book_is_all_zero", t_an_emptied_book_is_all_zero},
            {"the_neighbours_stay_and_the_rows_are_used_again", t_the_neighbours_stay_and_the_rows_are_used_again})
