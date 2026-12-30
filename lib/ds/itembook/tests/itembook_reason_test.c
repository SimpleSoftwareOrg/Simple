#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/tests/itembook_kit.h"

enum { SKELETON = 2, FOLDER = 5, ALL = 0xFFFF, UNKNOWN = 99 };

static void refused(ctest_t *test, itembook_rc answer, itembook_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK(test, itembook_kit_unchanged());
}

static void open_roots(uint64_t count) {
    (void)itembook_kit_begin(KIT_FEW);
    for (uint64_t seq = 1; seq <= count; seq++) (void)itembook_kit_open(seq, 0);
}

static void t_two_reasons_are_one_pair(ctest_t *test) {
    open_roots(2);
    CHECK_EQ_U64(test, itembook_kit_wait_why(1, 2, KIT_WHY), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_wait_why(1, 2, FOLDER), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_state_pairs(), 1);
    CHECK_EQ_U64(test, itembook_kit_why(1, 2), KIT_BY_NEED | 1u << (FOLDER - 1));
    itembook_kit_remember();
    refused(test, itembook_kit_wait_why(1, 2, KIT_WHY), ITEMBOOK_WAITS_ALREADY);
    refused(test, itembook_kit_wait_why(1, 2, FOLDER), ITEMBOOK_WAITS_ALREADY);
    refused(test, itembook_kit_wait_why(2, 1, SKELETON), ITEMBOOK_RING);
}

static void t_it_is_free_when_the_last_reason_goes(ctest_t *test) {
    open_roots(2);
    (void)itembook_kit_wait_why(1, 2, KIT_WHY);
    (void)itembook_kit_wait_why(1, 2, FOLDER);
    itembook_kit_remember();
    refused(test, itembook_kit_free_why(1, 2, SKELETON), ITEMBOOK_DOES_NOT_WAIT);
    CHECK_EQ_U64(test, itembook_kit_free_why(1, 2, FOLDER), ITEMBOOK_APPLIED);
    CHECK(test, itembook_kit_waits(1));
    CHECK_EQ_U64(test, itembook_kit_why(1, 2), KIT_BY_NEED);
    itembook_kit_remember();
    refused(test, itembook_kit_free_why(1, 2, FOLDER), ITEMBOOK_DOES_NOT_WAIT);
    CHECK_EQ_U64(test, itembook_kit_free_why(1, 2, KIT_WHY), ITEMBOOK_APPLIED);
    CHECK(test, !itembook_kit_waits(1));
    CHECK_EQ_U64(test, itembook_kit_state_pairs(), 0);
    CHECK_EQ_U64(test, itembook_kit_wait(2, 1), ITEMBOOK_APPLIED);
}

static void t_a_pair_holds_16_reasons(ctest_t *test) {
    open_roots(2);
    for (uint32_t why = 1; why <= ITEMBOOK_WHY_MOST; why++) {
        CHECK_EQ_U64(test, itembook_kit_wait_why(1, 2, why), ITEMBOOK_APPLIED);
        CHECK_EQ_U64(test, itembook_kit_why(1, 2), (1u << why) - 1u);
    }
    CHECK_EQ_U64(test, itembook_kit_why(1, 2), ALL);
    for (uint32_t why = 1; why <= ITEMBOOK_WHY_MOST; why++) {
        CHECK(test, itembook_kit_waits(1));
        CHECK_EQ_U64(test, itembook_kit_free_why(1, 2, why), ITEMBOOK_APPLIED);
    }
    CHECK(test, !itembook_kit_waits(1));
}

static void t_a_reason_outside_1_to_16_is_refused(ctest_t *test) {
    open_roots(2);
    (void)itembook_kit_wait(1, 2);
    itembook_kit_remember();
    refused(test, itembook_kit_wait_why(1, 2, 0), ITEMBOOK_UNKNOWN_VALUE);
    refused(test, itembook_kit_wait_why(1, 2, ITEMBOOK_WHY_MOST + 1), ITEMBOOK_UNKNOWN_VALUE);
    refused(test, itembook_kit_free_why(1, 2, 0), ITEMBOOK_UNKNOWN_VALUE);
    refused(test, itembook_kit_free_why(1, 2, ITEMBOOK_WHY_MOST + 1), ITEMBOOK_UNKNOWN_VALUE);
    refused(test, itembook_kit_wait_why(1, UNKNOWN, 0), ITEMBOOK_NO_SUCH_ITEM);
}

static void t_each_pair_keeps_its_own_reasons(ctest_t *test) {
    open_roots(5);
    (void)itembook_kit_wait_why(1, 5, 5);
    (void)itembook_kit_wait_why(1, 3, 1);
    (void)itembook_kit_wait_why(1, 4, 4);
    (void)itembook_kit_wait_why(1, 2, 2);
    (void)itembook_kit_wait_why(1, 3, ITEMBOOK_WHY_MOST);
    (void)itembook_kit_free_why(1, 2, 2);
    CHECK_EQ_U64(test, itembook_kit_why(1, 3), 0x8001);
    CHECK_EQ_U64(test, itembook_kit_why(1, 4), 0x8);
    (void)itembook_kit_close(4);
    CHECK_EQ_U64(test, itembook_kit_why(1, 3), 0x8001);
    CHECK_EQ_U64(test, itembook_kit_why(1, 4), 0);
    CHECK_EQ_U64(test, itembook_kit_why(1, 5), 0x10);
}

static void t_a_close_ends_all_reasons_of_a_pair(ctest_t *test) {
    open_roots(3);
    (void)itembook_kit_wait_why(1, 2, KIT_WHY);
    (void)itembook_kit_wait_why(1, 2, FOLDER);
    (void)itembook_kit_double(2, 3);
    CHECK_EQ_U64(test, itembook_kit_why(1, 3), KIT_BY_DOUBLE);
    (void)itembook_kit_wait_why(1, 3, FOLDER);
    (void)itembook_kit_close(3);
    CHECK(test, !itembook_kit_waits(1));
    CHECK_EQ_U64(test, itembook_kit_state_pairs(), 0);
}

CTEST_SUITE("itembook_reason",
            {"two_reasons_are_one_pair", t_two_reasons_are_one_pair},
            {"it_is_free_when_the_last_reason_goes", t_it_is_free_when_the_last_reason_goes},
            {"a_pair_holds_16_reasons", t_a_pair_holds_16_reasons},
            {"a_reason_outside_1_to_16_is_refused", t_a_reason_outside_1_to_16_is_refused},
            {"each_pair_keeps_its_own_reasons", t_each_pair_keeps_its_own_reasons},
            {"a_close_ends_all_reasons_of_a_pair", t_a_close_ends_all_reasons_of_a_pair})
