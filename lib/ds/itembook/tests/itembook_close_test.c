#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/tests/itembook_kit.h"

enum { UNKNOWN = 99 };

static void refused(ctest_t *test, itembook_rc answer, itembook_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK(test, itembook_kit_unchanged());
}

static void open_line(void) {
    (void)itembook_kit_begin(KIT_FEW);
    for (uint64_t seq = 1; seq <= 4; seq++) (void)itembook_kit_open(seq, seq - 1);
}

static void t_a_closed_item_says_how_when_and_by_which_other(ctest_t *test) {
    const itembook *book = itembook_kit_begin(KIT_FEW);
    for (uint32_t how = ITEMBOOK_APPROVED; how <= ITEMBOOK_ALREADY_DONE; how++) {
        itembook_close fact = {.item = {.seq = how}, .other = {.seq = UNKNOWN}, .time_ms = KIT_TIME + how, .how = (itembook_how)how};
        (void)itembook_kit_open(how, 0);
        CHECK_EQ_U64(test, itembook_closed(book, &fact), ITEMBOOK_APPLIED);
        CHECK_EQ_U64(test, itembook_kit_row(how)->how, how);
        CHECK_EQ_U64(test, itembook_kit_row(how)->other.seq, UNKNOWN);
        CHECK_EQ_U64(test, itembook_kit_row(how)->closed_ms, KIT_TIME + how);
    }
    CHECK_EQ_U64(test, itembook_kit_state_open(), 0);
}

static void t_a_close_without_a_known_how_is_refused(ctest_t *test) {
    const itembook *book = itembook_kit_begin(KIT_FEW);
    itembook_close fact = {.item = {.seq = 1}, .how = ITEMBOOK_OPEN};
    (void)itembook_kit_open(1, 0);
    itembook_kit_remember();
    refused(test, itembook_closed(book, &fact), ITEMBOOK_UNKNOWN_VALUE);
    fact.how = (itembook_how)(ITEMBOOK_ALREADY_DONE + 1);
    refused(test, itembook_closed(book, &fact), ITEMBOOK_UNKNOWN_VALUE);
    refused(test, itembook_kit_close(UNKNOWN), ITEMBOOK_NO_SUCH_ITEM);
}

static void t_a_parent_with_an_open_child_does_not_close(ctest_t *test) {
    open_line();
    (void)itembook_kit_open(5, 1);
    (void)itembook_kit_close(5);
    itembook_kit_remember();
    refused(test, itembook_kit_close(1), ITEMBOOK_CHILD_IS_OPEN);
    refused(test, itembook_kit_close(2), ITEMBOOK_CHILD_IS_OPEN);
    refused(test, itembook_kit_close(3), ITEMBOOK_CHILD_IS_OPEN);
    for (uint64_t seq = 4; seq > 1; seq--) {
        CHECK_EQ_U64(test, itembook_kit_close(seq), ITEMBOOK_APPLIED);
        if (seq > 2) CHECK_EQ_U64(test, itembook_kit_close(1), ITEMBOOK_CHILD_IS_OPEN);
    }
    CHECK_EQ_U64(test, itembook_kit_close(1), ITEMBOOK_APPLIED);
}

static void t_a_closed_item_changes_no_more(ctest_t *test) {
    (void)itembook_kit_begin(KIT_FEW);
    (void)itembook_kit_open(1, 0);
    (void)itembook_kit_open(2, 0);
    (void)itembook_kit_close(1);
    itembook_kit_remember();
    refused(test, itembook_kit_open(1, 0), ITEMBOOK_KEY_USED);
    refused(test, itembook_kit_open(3, 1), ITEMBOOK_PARENT_CLOSED);
    refused(test, itembook_kit_move(1, 1), ITEMBOOK_ITEM_CLOSED);
    refused(test, itembook_kit_begin_stage(1, KIT_STAGE + 1), ITEMBOOK_ITEM_CLOSED);
    refused(test, itembook_kit_end_stage(1, KIT_STAGE), ITEMBOOK_ITEM_CLOSED);
    refused(test, itembook_kit_wait(1, 2), ITEMBOOK_ITEM_CLOSED);
    refused(test, itembook_kit_wait(2, 1), ITEMBOOK_ITEM_CLOSED);
    refused(test, itembook_kit_free(1, 2), ITEMBOOK_ITEM_CLOSED);
    refused(test, itembook_kit_free(2, 1), ITEMBOOK_ITEM_CLOSED);
    refused(test, itembook_kit_close(1), ITEMBOOK_ITEM_CLOSED);
}

static void t_a_close_ends_the_waiting_on_both_sides(ctest_t *test) {
    (void)itembook_kit_begin(KIT_FEW);
    for (uint64_t seq = 1; seq <= 5; seq++) (void)itembook_kit_open(seq, 0);
    (void)itembook_kit_wait(1, 2);
    (void)itembook_kit_wait(2, 3);
    (void)itembook_kit_wait(4, 5);
    (void)itembook_kit_close(2);
    CHECK(test, !itembook_kit_waits(1) && !itembook_kit_waits(2) && itembook_kit_waits(4));
    CHECK_EQ_U64(test, itembook_kit_state_pairs(), 1);
    CHECK_EQ_U64(test, itembook_kit_wait(3, 1), ITEMBOOK_APPLIED);
}

CTEST_SUITE("itembook_close",
            {"a_closed_item_says_how_when_and_by_which_other", t_a_closed_item_says_how_when_and_by_which_other},
            {"a_close_without_a_known_how_is_refused", t_a_close_without_a_known_how_is_refused},
            {"a_parent_with_an_open_child_does_not_close", t_a_parent_with_an_open_child_does_not_close},
            {"a_closed_item_changes_no_more", t_a_closed_item_changes_no_more},
            {"a_close_ends_the_waiting_on_both_sides", t_a_close_ends_the_waiting_on_both_sides})
