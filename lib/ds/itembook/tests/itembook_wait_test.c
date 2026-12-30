#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/tests/itembook_kit.h"

enum { UNKNOWN = 99, CHAIN = 60 };

static void refused(ctest_t *test, itembook_rc answer, itembook_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK(test, itembook_kit_unchanged());
}

static void open_roots(uint64_t count) {
    (void)itembook_kit_begin(KIT_FEW);
    for (uint64_t seq = 1; seq <= count; seq++) (void)itembook_kit_open(seq, 0);
}

static void t_an_item_waits_until_it_is_freed(ctest_t *test) {
    open_roots(3);
    CHECK(test, !itembook_kit_waits(1));
    CHECK_EQ_U64(test, itembook_kit_wait(1, 2), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_wait(1, 3), ITEMBOOK_APPLIED);
    CHECK(test, itembook_kit_waits(1) && !itembook_kit_waits(2) && !itembook_kit_waits(3) && !itembook_kit_waits(UNKNOWN));
    CHECK_EQ_U64(test, itembook_kit_free(1, 2), ITEMBOOK_APPLIED);
    CHECK(test, itembook_kit_waits(1));
    CHECK_EQ_U64(test, itembook_kit_free(1, 3), ITEMBOOK_APPLIED);
    CHECK(test, !itembook_kit_waits(1));
}

static void t_a_pair_is_entered_once(ctest_t *test) {
    open_roots(3);
    (void)itembook_kit_wait(1, 2);
    itembook_kit_remember();
    refused(test, itembook_kit_wait(1, 2), ITEMBOOK_WAITS_ALREADY);
    refused(test, itembook_kit_free(1, 3), ITEMBOOK_DOES_NOT_WAIT);
    refused(test, itembook_kit_free(1, 1), ITEMBOOK_DOES_NOT_WAIT);
    refused(test, itembook_kit_free(2, 1), ITEMBOOK_DOES_NOT_WAIT);
    refused(test, itembook_kit_wait(1, UNKNOWN), ITEMBOOK_NO_SUCH_ITEM);
    refused(test, itembook_kit_wait(UNKNOWN, 1), ITEMBOOK_NO_SUCH_ITEM);
}

static void t_a_ring_of_waiting_is_refused(ctest_t *test) {
    open_roots(3);
    itembook_kit_remember();
    refused(test, itembook_kit_wait(1, 1), ITEMBOOK_RING);
    (void)itembook_kit_wait(1, 2);
    itembook_kit_remember();
    refused(test, itembook_kit_wait(2, 1), ITEMBOOK_RING);
    (void)itembook_kit_wait(2, 3);
    itembook_kit_remember();
    refused(test, itembook_kit_wait(3, 1), ITEMBOOK_RING);
    (void)itembook_kit_free(1, 2);
    CHECK_EQ_U64(test, itembook_kit_wait(3, 1), ITEMBOOK_APPLIED);
    (void)itembook_kit_open(4, 1);
    itembook_kit_remember();
    refused(test, itembook_kit_wait(1, 4), ITEMBOOK_RING);
    refused(test, itembook_kit_wait(4, 2), ITEMBOOK_RING);
}

static void t_a_parent_and_its_child_do_not_wait_for_each_other(ctest_t *test) {
    (void)itembook_kit_begin(KIT_FEW);
    (void)itembook_kit_open(1, 0);
    (void)itembook_kit_open(2, 1);
    (void)itembook_kit_open(3, 2);
    itembook_kit_remember();
    refused(test, itembook_kit_wait(1, 2), ITEMBOOK_RING);
    refused(test, itembook_kit_wait(1, 3), ITEMBOOK_RING);
    refused(test, itembook_kit_wait(2, 1), ITEMBOOK_RING);
    refused(test, itembook_kit_wait(3, 1), ITEMBOOK_RING);
}

static void open_two_families(void) {
    (void)itembook_kit_begin(KIT_FEW);
    (void)itembook_kit_open(1, 0);
    (void)itembook_kit_open(2, 1);
    (void)itembook_kit_open(3, 1);
    (void)itembook_kit_open(4, 3);
    (void)itembook_kit_open(5, 0);
    (void)itembook_kit_open(6, 5);
}

static void t_a_ring_through_a_parent_is_refused(ctest_t *test) {
    open_two_families();
    (void)itembook_kit_wait(5, 1);
    itembook_kit_remember();
    refused(test, itembook_kit_wait(4, 5), ITEMBOOK_RING);
    refused(test, itembook_kit_wait(4, 6), ITEMBOOK_RING);
    refused(test, itembook_kit_wait(1, 6), ITEMBOOK_RING);
    open_two_families();
    (void)itembook_kit_wait(1, 5);
    itembook_kit_remember();
    refused(test, itembook_kit_wait(5, 4), ITEMBOOK_RING);
    refused(test, itembook_kit_wait(6, 2), ITEMBOOK_RING);
}

static void t_brothers_wait_for_each_other(ctest_t *test) {
    open_two_families();
    CHECK_EQ_U64(test, itembook_kit_wait(2, 3), ITEMBOOK_APPLIED);
    itembook_kit_remember();
    refused(test, itembook_kit_wait(4, 2), ITEMBOOK_RING);
    CHECK_EQ_U64(test, itembook_kit_wait(2, 6), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_wait(6, 4), ITEMBOOK_APPLIED);
}

static void t_children_wait_with_their_parent(ctest_t *test) {
    open_two_families();
    (void)itembook_kit_wait(3, 5);
    CHECK(test, itembook_kit_waits(3) && itembook_kit_waits(4));
    CHECK(test, !itembook_kit_waits(1) && !itembook_kit_waits(2) && !itembook_kit_waits(5));
}

static void t_a_long_way_back_is_found(ctest_t *test) {
    open_roots(CHAIN);
    for (uint64_t seq = 1; seq < CHAIN; seq++) CHECK_EQ_U64(test, itembook_kit_wait(seq, seq + 1), ITEMBOOK_APPLIED);
    for (uint64_t seq = 1; seq + 2 <= CHAIN; seq++) CHECK_EQ_U64(test, itembook_kit_wait(seq, seq + 2), ITEMBOOK_APPLIED);
    itembook_kit_remember();
    refused(test, itembook_kit_wait(CHAIN, 1), ITEMBOOK_RING);
    CHECK_EQ_U64(test, itembook_kit_wait(1, CHAIN), ITEMBOOK_APPLIED);
}

CTEST_SUITE("itembook_wait",
            {"an_item_waits_until_it_is_freed", t_an_item_waits_until_it_is_freed},
            {"a_pair_is_entered_once", t_a_pair_is_entered_once},
            {"a_ring_of_waiting_is_refused", t_a_ring_of_waiting_is_refused},
            {"a_parent_and_its_child_do_not_wait_for_each_other", t_a_parent_and_its_child_do_not_wait_for_each_other},
            {"a_ring_through_a_parent_is_refused", t_a_ring_through_a_parent_is_refused},
            {"brothers_wait_for_each_other", t_brothers_wait_for_each_other},
            {"children_wait_with_their_parent", t_children_wait_with_their_parent},
            {"a_long_way_back_is_found", t_a_long_way_back_is_found})
