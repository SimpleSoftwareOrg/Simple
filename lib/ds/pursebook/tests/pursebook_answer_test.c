#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/pursebook/pursebook.h"
#include "lib/ds/pursebook/tests/pursebook_kit.h"

static void refused(ctest_t *test, pursebook_rc answer, pursebook_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK(test, pursebook_kit_unchanged());
}

static void t_the_same_answer_twice_is_counted_once(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600);
    (void)pursebook_kit_reserve(KIT_RUN + 1, KIT_KEY, 100);
    (void)pursebook_kit_use(KIT_RUN, 1, 10);
    (void)pursebook_kit_use(KIT_RUN, 3, 20);
    pursebook_kit_remember();
    refused(test, pursebook_kit_use(KIT_RUN, 1, 10), PURSEBOOK_REPEATED);
    refused(test, pursebook_kit_use(KIT_RUN, 3, 5000), PURSEBOOK_REPEATED);
    CHECK_EQ_U64(test, pursebook_kit_use(KIT_RUN, 2, 40), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_use(KIT_RUN + 1, 1, 80), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).used, 150);
    (void)pursebook_kit_end(KIT_RUN);
    pursebook_kit_remember();
    for (uint64_t number = 1; number <= 3; number++) refused(test, pursebook_kit_use(KIT_RUN, number, 10), PURSEBOOK_REPEATED);
}

static void t_answers_come_in_any_order_within_64(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 600);
    pursebook_kit_remember();
    refused(test, pursebook_kit_use(KIT_RUN, 0, 1), PURSEBOOK_INCOMPLETE);
    refused(test, pursebook_kit_use(KIT_RUN, PURSEBOOK_ANSWERS_AHEAD + 1, 1), PURSEBOOK_ANSWERS_MISSING);
    for (uint64_t number = PURSEBOOK_ANSWERS_AHEAD; number > 0; number--) {
        CHECK_EQ_U64(test, pursebook_kit_use(KIT_RUN, number, 1), PURSEBOOK_APPLIED);
        CHECK_EQ_U64(test, pursebook_kit_use(KIT_RUN, number, 1), PURSEBOOK_REPEATED);
    }
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).used, PURSEBOOK_ANSWERS_AHEAD);
    CHECK_EQ_U64(test, pursebook_kit_use(KIT_RUN, PURSEBOOK_ANSWERS_AHEAD * 2, 1), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_use(KIT_RUN, PURSEBOOK_ANSWERS_AHEAD * 2 + 1, 1), PURSEBOOK_ANSWERS_MISSING);
}

static void t_a_use_above_the_reservation_closes_the_purse(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 100);
    CHECK_EQ_U64(test, pursebook_kit_use(KIT_RUN, 1, 100), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).state, PURSEBOOK_OPEN);
    CHECK_EQ_U64(test, pursebook_kit_use(KIT_RUN, 2, 1), PURSEBOOK_APPLIED_AND_CLOSED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).used, 101);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).state, PURSEBOOK_ABOVE_RESERVATION);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).room, 0);
    pursebook_kit_remember();
    refused(test, pursebook_kit_reserve(KIT_RUN + 1, KIT_KEY, 1), PURSEBOOK_CLOSED);
    CHECK_EQ_U64(test, pursebook_kit_say(KIT_KEY, KIT_LIMIT, PURSEBOOK_MONTH, KIT_NOW), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).room, KIT_LIMIT - 101);
}

static void t_a_use_is_counted_fully_also_above_the_limit(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 100);
    (void)pursebook_kit_reserve(KIT_RUN + 1, KIT_KEY, 900);
    CHECK_EQ_U64(test, pursebook_kit_use(KIT_RUN, 1, 5000), PURSEBOOK_APPLIED_AND_CLOSED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).used, 5000);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).reserved, 900);
    CHECK_EQ_U64(test, pursebook_kit_use(KIT_RUN + 1, 1, 30), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).used, 5030);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).state, PURSEBOOK_ABOVE_RESERVATION);
}

static void t_an_answer_after_the_end_is_counted(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 100);
    (void)pursebook_kit_end(KIT_RUN);
    CHECK_EQ_U64(test, pursebook_kit_use(KIT_RUN, 1, 0), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_use(KIT_RUN, 2, 100), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).state, PURSEBOOK_OPEN);
    CHECK_EQ_U64(test, pursebook_kit_use(KIT_RUN, 3, 7), PURSEBOOK_APPLIED_AND_CLOSED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).used, 107);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).reserved, 0);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).state, PURSEBOOK_ABOVE_RESERVATION);
}

static void t_an_answer_after_the_end_closes_a_purse_without_room(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 100);
    (void)pursebook_kit_end(KIT_RUN);
    (void)pursebook_kit_reserve(KIT_RUN + 1, KIT_KEY, KIT_LIMIT);
    CHECK_EQ_U64(test, pursebook_kit_use(KIT_RUN, 1, 7), PURSEBOOK_APPLIED_AND_CLOSED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).state, PURSEBOOK_ABOVE_LIMIT);
    CHECK_EQ_U64(test, pursebook_kit_use(KIT_RUN, 2, 7), PURSEBOOK_APPLIED);
}

static void t_the_largest_uses_do_not_begin_at_zero_again(ctest_t *test) {
    CHECK(test, pursebook_kit_open(PURSEBOOK_MONTH) != NULL);
    (void)pursebook_kit_reserve(KIT_RUN, KIT_KEY, 100);
    (void)pursebook_kit_use(KIT_RUN, 1, 30);
    (void)pursebook_kit_use(KIT_RUN, 2, UINT64_MAX);
    (void)pursebook_kit_use(KIT_RUN, 3, UINT64_MAX);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).used, UINT64_MAX);
    CHECK_EQ_U64(test, pursebook_kit_say(KIT_KEY, INT64_MAX, PURSEBOOK_MONTH, KIT_NOW), PURSEBOOK_APPLIED_AND_CLOSED);
}

CTEST_SUITE("pursebook_answer",
            {"the_same_answer_twice_is_counted_once", t_the_same_answer_twice_is_counted_once},
            {"answers_come_in_any_order_within_64", t_answers_come_in_any_order_within_64},
            {"a_use_above_the_reservation_closes_the_purse", t_a_use_above_the_reservation_closes_the_purse},
            {"a_use_is_counted_fully_also_above_the_limit", t_a_use_is_counted_fully_also_above_the_limit},
            {"an_answer_after_the_end_is_counted", t_an_answer_after_the_end_is_counted},
            {"an_answer_after_the_end_closes_a_purse_without_room", t_an_answer_after_the_end_closes_a_purse_without_room},
            {"the_largest_uses_do_not_begin_at_zero_again", t_the_largest_uses_do_not_begin_at_zero_again})
