#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/tests/itembook_kit.h"

enum { WAITERS = 65, TWICE = 80, MATTER = 90, UNKNOWN = 199 };

static void open_roots(uint64_t count) {
    (void)itembook_kit_begin(KIT_FEW);
    for (uint64_t seq = 1; seq <= count; seq++) (void)itembook_kit_open(seq, 0);
}

static void t_who_waited_for_a_double_waits_for_the_other_one(ctest_t *test) {
    open_roots(MATTER);
    for (uint64_t seq = 1; seq <= WAITERS; seq++) (void)itembook_kit_wait(seq, TWICE);
    CHECK_EQ_U64(test, itembook_kit_double(TWICE, MATTER), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_state_pairs(), WAITERS);
    for (uint64_t seq = 1; seq <= WAITERS; seq++) {
        CHECK_EQ_U64(test, itembook_kit_why(seq, MATTER), KIT_BY_DOUBLE);
        CHECK(test, itembook_kit_waits(seq));
    }
    CHECK(test, !itembook_kit_waits(MATTER) && !itembook_kit_waits(TWICE) && !itembook_kit_waits(WAITERS + 1));
    (void)itembook_kit_close(MATTER);
    CHECK_EQ_U64(test, itembook_kit_state_pairs(), 0);
}

static void t_a_double_makes_no_ring(ctest_t *test) {
    open_roots(6);
    (void)itembook_kit_wait(1, 5);
    (void)itembook_kit_wait(2, 5);
    (void)itembook_kit_wait(3, 5);
    (void)itembook_kit_wait(6, 4);
    (void)itembook_kit_wait(4, 2);
    CHECK_EQ_U64(test, itembook_kit_double(5, 6), ITEMBOOK_APPLIED);
    CHECK(test, itembook_kit_waits(6) && itembook_kit_waits(4) && !itembook_kit_waits(2));
    CHECK_EQ_U64(test, itembook_kit_why(1, 6), KIT_BY_DOUBLE);
    CHECK_EQ_U64(test, itembook_kit_why(3, 6), KIT_BY_DOUBLE);
    CHECK_EQ_U64(test, itembook_kit_state_pairs(), 4);
    itembook_kit_remember();
    CHECK_EQ_U64(test, itembook_kit_wait(2, 6), ITEMBOOK_RING);
    CHECK(test, itembook_kit_unchanged());
}

static void t_nobody_waits_for_itself_or_its_own_family(ctest_t *test) {
    (void)itembook_kit_begin(KIT_FEW);
    for (uint64_t seq = 1; seq <= 4; seq++) (void)itembook_kit_open(seq, seq - 1);
    (void)itembook_kit_open(5, 1);
    (void)itembook_kit_open(6, 0);
    for (uint64_t seq = 1; seq <= 5; seq++) (void)itembook_kit_wait(seq, 6);
    CHECK_EQ_U64(test, itembook_kit_double(6, 3), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_state_pairs(), 1);
    CHECK_EQ_U64(test, itembook_kit_why(5, 3), KIT_BY_DOUBLE);
    CHECK(test, !itembook_kit_waits(3) && !itembook_kit_waits(4));
}

static void t_whoever_waits_for_both_waits_once(ctest_t *test) {
    open_roots(5);
    (void)itembook_kit_wait(1, 2);
    (void)itembook_kit_wait(1, 3);
    (void)itembook_kit_wait(1, 4);
    (void)itembook_kit_double(2, 3);
    CHECK_EQ_U64(test, itembook_kit_state_pairs(), 2);
    CHECK_EQ_U64(test, itembook_kit_why(1, 3), KIT_BY_NEED | KIT_BY_DOUBLE);
    CHECK_EQ_U64(test, itembook_kit_why(1, 4), KIT_BY_NEED);
    (void)itembook_kit_double(4, 5);
    CHECK_EQ_U64(test, itembook_kit_why(1, 5), KIT_BY_DOUBLE);
    CHECK_EQ_U64(test, itembook_kit_wait_why(1, 5, ITEMBOOK_WHY_DOUBLE), ITEMBOOK_WAITS_ALREADY);
    (void)itembook_kit_double(5, 3);
    CHECK_EQ_U64(test, itembook_kit_state_pairs(), 1);
    CHECK_EQ_U64(test, itembook_kit_why(1, 3), KIT_BY_NEED | KIT_BY_DOUBLE);
    CHECK_EQ_U64(test, itembook_kit_free(1, 3), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_why(1, 3), KIT_BY_DOUBLE);
    CHECK_EQ_U64(test, itembook_kit_free_why(1, 3, ITEMBOOK_WHY_DOUBLE), ITEMBOOK_APPLIED);
    CHECK(test, !itembook_kit_waits(1));
}

static void moved_among_others(ctest_t *test, uint64_t twice, uint64_t matter) {
    open_roots(8);
    for (uint64_t seq = 1; seq <= 3; seq++) {
        for (uint64_t other = 4; other <= 8; other++) {
            if (other != matter) (void)itembook_kit_wait(seq, other);
        }
    }
    (void)itembook_kit_double(twice, matter);
    CHECK_EQ_U64(test, itembook_kit_state_pairs(), 12);
    for (uint64_t seq = 1; seq <= 3; seq++) {
        for (uint64_t other = 4; other <= 8; other++) {
            uint32_t wanted = other == matter ? KIT_BY_DOUBLE : KIT_BY_NEED;
            CHECK_EQ_U64(test, itembook_kit_why(seq, other), other == twice ? 0 : wanted);
        }
    }
    for (uint64_t seq = 1; seq <= 3; seq++) {
        CHECK_EQ_U64(test, itembook_kit_free_why(seq, matter, ITEMBOOK_WHY_DOUBLE), ITEMBOOK_APPLIED);
    }
}

static void t_other_waits_stay_as_they_are(ctest_t *test) {
    moved_among_others(test, 4, 8);
    moved_among_others(test, 8, 4);
    moved_among_others(test, 6, 7);
    moved_among_others(test, 5, 7);
    moved_among_others(test, 7, 5);
}

static void t_a_double_of_a_double_waits_for_the_last_one(ctest_t *test) {
    open_roots(5);
    (void)itembook_kit_double(2, 3);
    (void)itembook_kit_double(3, 4);
    (void)itembook_kit_wait(1, 5);
    (void)itembook_kit_double(5, 2);
    CHECK_EQ_U64(test, itembook_kit_why(1, 4), KIT_BY_DOUBLE);
}

static void waits_no_more(ctest_t *test, uint64_t other) {
    (void)itembook_kit_wait(1, 2);
    CHECK_EQ_U64(test, itembook_kit_double(2, other), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_state_pairs(), 0);
}

static void t_without_an_open_other_one_the_waiting_ends(ctest_t *test) {
    open_roots(3);
    waits_no_more(test, UNKNOWN);
    open_roots(3);
    waits_no_more(test, 2);
    open_roots(3);
    (void)itembook_kit_close(3);
    waits_no_more(test, 3);
    open_roots(4);
    (void)itembook_kit_double(3, 4);
    (void)itembook_kit_double(4, 3);
    waits_no_more(test, 3);
}

static void t_only_a_double_moves_who_waits(ctest_t *test) {
    for (uint32_t how = ITEMBOOK_APPROVED; how <= ITEMBOOK_ALREADY_DONE; how++) {
        const itembook *book = itembook_kit_begin(KIT_FEW);
        itembook_close fact = {.item = {.seq = 2}, .other = {.seq = 3}, .time_ms = KIT_TIME, .how = (itembook_how)how};
        for (uint64_t seq = 1; seq <= 3; seq++) (void)itembook_kit_open(seq, 0);
        (void)itembook_kit_wait(1, 2);
        CHECK_EQ_U64(test, itembook_closed(book, &fact), ITEMBOOK_APPLIED);
        CHECK_EQ_U64(test, itembook_kit_waits(1), how == ITEMBOOK_DOUBLE);
    }
}

static void t_who_is_unknown_waits_for_nobody(ctest_t *test) {
    open_roots(2);
    (void)itembook_kit_wait(1, 2);
    CHECK_EQ_U64(test, itembook_kit_why(1, 2), KIT_BY_NEED);
    CHECK_EQ_U64(test, itembook_kit_why(2, 1), 0);
    CHECK_EQ_U64(test, itembook_kit_why(UNKNOWN, 2), 0);
    CHECK_EQ_U64(test, itembook_kit_why(1, UNKNOWN), 0);
}

CTEST_SUITE("itembook_double",
            {"who_waited_for_a_double_waits_for_the_other_one", t_who_waited_for_a_double_waits_for_the_other_one},
            {"a_double_makes_no_ring", t_a_double_makes_no_ring},
            {"nobody_waits_for_itself_or_its_own_family", t_nobody_waits_for_itself_or_its_own_family},
            {"whoever_waits_for_both_waits_once", t_whoever_waits_for_both_waits_once},
            {"other_waits_stay_as_they_are", t_other_waits_stay_as_they_are},
            {"a_double_of_a_double_waits_for_the_last_one", t_a_double_of_a_double_waits_for_the_last_one},
            {"without_an_open_other_one_the_waiting_ends", t_without_an_open_other_one_the_waiting_ends},
            {"only_a_double_moves_who_waits", t_only_a_double_moves_who_waits},
            {"who_is_unknown_waits_for_nobody", t_who_is_unknown_waits_for_nobody})
