#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/keyring/tests/keyring_bench.h"

enum { ALL_THREE = 7, WITHOUT_1 = 6, TRIES = 32 };

static keyring_lock lock_now(void) {
    const keyring_state *state = keyring_bench_state();
    return keyring_lock_of(&state->openers, &state->book, &state->run);
}

static uint64_t wanted_now(void) {
    keyring_book_lock_wanted wanted = {.number = 0};
    return keyring_bench_said(KEYRING_BENCH_LOCK_WANTED, 0, &wanted, sizeof wanted) ? wanted.number : 0u;
}

static void t_no_lock_is_wanted_without_a_paper_opener(ctest_t *test) {
    keyring_opener_asked first = keyring_bench_asking(KEYRING_MACHINE, 1, 0);
    keyring_opener_asked paper = keyring_bench_asking(KEYRING_PAPER, 0, 0);
    CHECK(test, keyring_bench_open(false));
    CHECK_EQ_U64(test, keyring_bench_let_in(&first, 1), ACTS_DONE);
    CHECK_EQ_U64(test, wanted_now(), 0);
    CHECK_EQ_U64(test, lock_now(), KEYRING_LOCK_NOT_YET);
    CHECK_EQ_U64(test, keyring_bench_let_in(&paper, 2), ACTS_DONE);
    CHECK_EQ_U64(test, wanted_now(), 1);
    CHECK_EQ_U64(test, lock_now(), KEYRING_LOCK_WAITS);
    CHECK(test, keyring_bench_lock(1, 3));
    CHECK_EQ_U64(test, lock_now(), KEYRING_LOCK_DONE);
    CHECK(test, keyring_bench_open(false));
    CHECK_EQ_U64(test, keyring_bench_let_in(&paper, 2), ACTS_DONE);
    CHECK_EQ_U64(test, wanted_now(), 0);
    CHECK_EQ_U64(test, keyring_bench_let_in(&first, 1), ACTS_DONE);
    CHECK_EQ_U64(test, wanted_now(), 1);
}

static void t_a_lock_for_the_old_list_is_wanted_again(ctest_t *test) {
    CHECK(test, keyring_bench_open_ready());
    CHECK(test, keyring_bench_lock(10, ALL_THREE));
    CHECK_EQ_U64(test, lock_now(), KEYRING_LOCK_DONE);
    CHECK_EQ_U64(test, keyring_bench_take_out(1, KEYRING_STOLEN), ACTS_DONE);
    CHECK_EQ_U64(test, wanted_now(), 11);
    CHECK_EQ_U64(test, lock_now(), KEYRING_LOCK_WAITS);
    CHECK(test, keyring_bench_lock(11, ALL_THREE));
    CHECK_EQ_U64(test, wanted_now(), 12);
    CHECK_EQ_U64(test, lock_now(), KEYRING_LOCK_WAITS);
    CHECK(test, keyring_bench_lock(12, WITHOUT_1));
    CHECK_EQ_U64(test, wanted_now(), 0);
    CHECK_EQ_U64(test, lock_now(), KEYRING_LOCK_DONE);
}

static void t_the_number_of_an_opener_that_left_is_not_given_at_once(ctest_t *test) {
    keyring_opener_asked wish = keyring_bench_asking(KEYRING_MACHINE, 9, 0);
    CHECK(test, keyring_bench_open_ready());
    CHECK(test, keyring_bench_lock(10, ALL_THREE));
    CHECK_EQ_U64(test, keyring_bench_take_out(1, KEYRING_STOLEN), ACTS_DONE);
    CHECK_EQ_U64(test, keyring_bench_let_in(&wish, 9), ACTS_DONE);
    CHECK(test, keyring_bench_opener(1) == NULL);
    CHECK(test, keyring_bench_opener(4) != NULL);
}

static uint64_t wanted_after_refusal(uint64_t number, uint8_t reason) {
    return keyring_bench_not_locked(number, reason) ? wanted_now() : UINT64_MAX;
}

static bool open_with_a_lock_that_waits(void) {
    return keyring_bench_open_ready() && keyring_bench_lock(10, ALL_THREE) && keyring_bench_take_out(1, KEYRING_STOLEN) == ACTS_DONE &&
           wanted_now() == 11u;
}

static void t_an_old_number_is_wanted_again_with_a_higher_one(ctest_t *test) {
    CHECK(test, open_with_a_lock_that_waits());
    CHECK_EQ_U64(test, wanted_after_refusal(11, KEYRING_WRITE_FAILED), 0);
    CHECK_EQ_U64(test, wanted_after_refusal(9, KEYRING_OLD_NUMBER), 0);
    CHECK_EQ_U64(test, wanted_after_refusal(11, KEYRING_OLD_NUMBER), 12);
    CHECK_EQ_U64(test, wanted_after_refusal(12, KEYRING_OLD_NUMBER), 14);
    CHECK_EQ_U64(test, wanted_after_refusal(14, KEYRING_OLD_NUMBER), 18);
}

static void t_a_lock_told_again_does_not_begin_the_tries_again(ctest_t *test) {
    CHECK(test, open_with_a_lock_that_waits());
    CHECK_EQ_U64(test, wanted_after_refusal(11, KEYRING_OLD_NUMBER), 12);
    CHECK_EQ_U64(test, wanted_after_refusal(12, KEYRING_OLD_NUMBER), 14);
    CHECK(test, keyring_bench_lock(10, ALL_THREE));
    CHECK_EQ_U64(test, wanted_now(), 0);
    CHECK(test, keyring_bench_lock(9, ALL_THREE));
    CHECK_EQ_U64(test, wanted_now(), 0);
    CHECK_EQ_U64(test, wanted_after_refusal(14, KEYRING_OLD_NUMBER), 18);
}

static void t_a_lock_below_the_wanted_number_wants_no_other(ctest_t *test) {
    CHECK(test, open_with_a_lock_that_waits());
    CHECK_EQ_U64(test, wanted_after_refusal(11, KEYRING_OLD_NUMBER), 12);
    CHECK_EQ_U64(test, wanted_after_refusal(12, KEYRING_OLD_NUMBER), 14);
    CHECK(test, keyring_bench_lock(13, ALL_THREE));
    CHECK_EQ_U64(test, wanted_now(), 0);
    CHECK_EQ_U64(test, lock_now(), KEYRING_LOCK_WAITS);
}

static void t_a_driver_that_always_says_old_is_asked_32_times(ctest_t *test) {
    uint64_t number = 11;
    CHECK(test, open_with_a_lock_that_waits());
    for (uint32_t index = 0; index < TRIES; index++) {
        uint64_t next = wanted_after_refusal(number, KEYRING_OLD_NUMBER);
        CHECK(test, next > number);
        number = next;
    }
    CHECK_EQ_U64(test, wanted_after_refusal(number, KEYRING_OLD_NUMBER), 0);
    CHECK_EQ_U64(test, lock_now(), KEYRING_LOCK_WAITS);
    CHECK(test, keyring_bench_start(2));
    CHECK_EQ_U64(test, wanted_now(), number + 1u);
    CHECK(test, keyring_bench_lock(number + 1u, WITHOUT_1));
    CHECK_EQ_U64(test, lock_now(), KEYRING_LOCK_DONE);
    CHECK_EQ_U64(test, wanted_after_refusal(number + 1u, KEYRING_OLD_NUMBER), 0);
}

static void t_a_start_wants_the_lock_that_is_still_open(ctest_t *test) {
    CHECK(test, keyring_bench_open_ready());
    CHECK_EQ_U64(test, lock_now(), KEYRING_LOCK_WAITS);
    CHECK(test, keyring_bench_start(2));
    CHECK_EQ_U64(test, wanted_now(), 3);
    CHECK(test, keyring_bench_lock(2, ALL_THREE));
    CHECK_EQ_U64(test, lock_now(), KEYRING_LOCK_WAITS);
    CHECK_EQ_U64(test, wanted_now(), 0);
    CHECK(test, keyring_bench_lock(3, ALL_THREE));
    CHECK_EQ_U64(test, lock_now(), KEYRING_LOCK_DONE);
    CHECK(test, keyring_bench_start(3));
    CHECK_EQ_U64(test, wanted_now(), 0);
}

static void t_the_highest_number_ends_the_locks(ctest_t *test) {
    CHECK(test, keyring_bench_open_ready());
    CHECK(test, keyring_bench_lock(INT64_MAX - 1, ALL_THREE));
    CHECK_EQ_U64(test, keyring_bench_take_out(1, KEYRING_GONE), ACTS_DONE);
    CHECK_EQ_U64(test, wanted_now(), INT64_MAX);
    CHECK(test, keyring_bench_lock(INT64_MAX, ALL_THREE));
    CHECK_EQ_U64(test, wanted_now(), 0);
    CHECK_EQ_U64(test, lock_now(), KEYRING_LOCK_WAITS);
}

CTEST_SUITE("keyring_relock", {"no_lock_is_wanted_without_a_paper_opener", t_no_lock_is_wanted_without_a_paper_opener},
            {"a_lock_for_the_old_list_is_wanted_again", t_a_lock_for_the_old_list_is_wanted_again},
            {"the_number_of_an_opener_that_left_is_not_given_at_once", t_the_number_of_an_opener_that_left_is_not_given_at_once},
            {"an_old_number_is_wanted_again_with_a_higher_one", t_an_old_number_is_wanted_again_with_a_higher_one},
            {"a_lock_told_again_does_not_begin_the_tries_again", t_a_lock_told_again_does_not_begin_the_tries_again},
            {"a_lock_below_the_wanted_number_wants_no_other", t_a_lock_below_the_wanted_number_wants_no_other},
            {"a_driver_that_always_says_old_is_asked_32_times", t_a_driver_that_always_says_old_is_asked_32_times},
            {"a_start_wants_the_lock_that_is_still_open", t_a_start_wants_the_lock_that_is_still_open},
            {"the_highest_number_ends_the_locks", t_the_highest_number_ends_the_locks})
