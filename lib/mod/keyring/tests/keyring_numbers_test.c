#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/keyring/tests/keyring_bench.h"

enum { MODEL = 1, LOGIN = 40, ALL_THREE = 7, WITHOUT_1 = 6, WITHOUT_3 = 3, NEW_ONES = 20, FAILED = 99 };

static uint32_t stale_of(uint16_t key) {
    return keyring_bench_key(key)->stale;
}

static uint64_t wanted_number(void) {
    return keyring_bench_state()->run.wanted_number;
}

static keyring_door door_now(void) {
    const keyring_state *state = keyring_bench_state();
    return keyring_door_of(&state->openers, &state->book, &state->run);
}

static uint32_t come_in(uint16_t machine) {
    keyring_opener_asked wish = keyring_bench_asking(KEYRING_MACHINE, machine, 0);
    return keyring_bench_let_in(&wish, machine);
}

static bool open_with_fresh_values(uint16_t stolen) {
    return keyring_bench_open_ready() && keyring_bench_change(MODEL, 1, KEYRING_SET) && keyring_bench_change(LOGIN, 1, KEYRING_SET) &&
           keyring_bench_take_out(stolen, KEYRING_STOLEN) == ACTS_DONE && keyring_bench_change(MODEL, 4, KEYRING_SET) &&
           keyring_bench_change(LOGIN, 4, KEYRING_SET) && stale_of(MODEL) == 0u && stale_of(LOGIN) == 0u;
}

static uint32_t stale_after_lock(uint64_t number, uint32_t openers) {
    return keyring_bench_lock(number, openers) ? stale_of(MODEL) : FAILED;
}

static void t_a_late_lock_for_a_stolen_machine_marks_the_new_value(ctest_t *test) {
    CHECK(test, open_with_fresh_values(3));
    CHECK_EQ_U64(test, come_in(9), ACTS_DONE);
    CHECK(test, keyring_bench_opener(3) == NULL);
    CHECK(test, keyring_bench_opener(4) != NULL);
    CHECK_EQ_U64(test, stale_after_lock(wanted_number() - 2u, ALL_THREE), KEYRING_STOLEN);
}

static void t_a_number_is_free_after_a_lock_without_it(ctest_t *test) {
    uint64_t first = 0;
    CHECK(test, open_with_fresh_values(3));
    first = wanted_number();
    CHECK_EQ_U64(test, come_in(9), ACTS_DONE);
    CHECK(test, keyring_bench_lock(first, WITHOUT_3));
    CHECK_EQ_U64(test, come_in(10), ACTS_DONE);
    CHECK(test, keyring_bench_opener(3) == NULL);
    CHECK(test, keyring_bench_lock(wanted_number(), WITHOUT_3 + 8 + 16));
    CHECK_EQ_U64(test, come_in(11), ACTS_DONE);
    CHECK_EQ_U64(test, keyring_bench_opener(3)->machine, 11);
    CHECK_EQ_U64(test, stale_after_lock(wanted_number(), 31), 0);
    CHECK_EQ_U64(test, stale_after_lock(wanted_number() - 1u, 31), KEYRING_STOLEN);
}

static void t_a_lock_that_still_names_it_frees_no_number(ctest_t *test) {
    CHECK(test, open_with_fresh_values(3));
    CHECK(test, keyring_bench_lock(wanted_number(), ALL_THREE));
    CHECK(test, keyring_bench_lock(wanted_number() - 1u, WITHOUT_3));
    CHECK_EQ_U64(test, come_in(9), ACTS_DONE);
    CHECK(test, keyring_bench_opener(3) == NULL);
    CHECK(test, keyring_bench_lock(wanted_number() - 1u, WITHOUT_3));
    CHECK_EQ_U64(test, come_in(10), ACTS_DONE);
    CHECK(test, keyring_bench_opener(3) == NULL);
}

static void t_an_older_book_told_late_marks_too(ctest_t *test) {
    keyring_book_locked other = {.number = 7, .bytes = 100, .openers = ALL_THREE, .digest = {1}};
    CHECK(test, open_with_fresh_values(1));
    CHECK_EQ_U64(test, stale_after_lock(7, WITHOUT_1), 0);
    CHECK_EQ_U64(test, stale_after_lock(6, WITHOUT_1), 0);
    CHECK_EQ_U64(test, stale_after_lock(6, ALL_THREE), KEYRING_STOLEN);
    CHECK_EQ_U64(test, keyring_bench_state()->book.number, 7);
    CHECK_EQ_U64(test, keyring_bench_count(KEYRING_BENCH_LOCK_WANTED), 0);
    CHECK(test, keyring_bench_change(MODEL, 5, KEYRING_SET));
    CHECK_EQ_U64(test, stale_of(MODEL), 0);
    CHECK(test, keyring_bench_step(KEYRING_BENCH_LOCKED, &other, sizeof other));
    CHECK_EQ_U64(test, stale_of(MODEL), KEYRING_STOLEN);
}

static void t_a_removed_key_is_marked_by_an_older_book(ctest_t *test) {
    CHECK(test, open_with_fresh_values(1));
    CHECK(test, keyring_bench_change(MODEL, 5, KEYRING_REMOVED));
    CHECK_EQ_U64(test, stale_after_lock(7, WITHOUT_1), 0);
    CHECK_EQ_U64(test, stale_after_lock(6, ALL_THREE), KEYRING_STOLEN);
}

static bool two_late_locks_after_a_removal(void) {
    return open_with_fresh_values(3) && keyring_bench_change(MODEL, 5, KEYRING_REMOVED) && keyring_bench_lock(1, WITHOUT_3) &&
           keyring_bench_lock(2, ALL_THREE);
}

static void t_a_removed_key_is_marked_by_the_second_of_two_late_locks(ctest_t *test) {
    keyring_key_changed same = keyring_bench_changing(MODEL, 4, KEYRING_SET);
    same.version = 6;
    CHECK(test, two_late_locks_after_a_removal());
    CHECK(test, keyring_bench_change(MODEL, 0, KEYRING_MISSING_AT_START));
    CHECK(test, keyring_bench_change(MODEL, 4, KEYRING_FOUND_AT_START));
    CHECK_EQ_U64(test, keyring_bench_key(MODEL)->version, 4);
    CHECK_EQ_U64(test, stale_of(MODEL), KEYRING_STOLEN);
    CHECK(test, two_late_locks_after_a_removal());
    CHECK(test, keyring_bench_change_with(&same));
    CHECK_EQ_U64(test, stale_of(MODEL), KEYRING_STOLEN);
    CHECK(test, keyring_bench_change(MODEL, 7, KEYRING_SET));
    CHECK_EQ_U64(test, stale_of(MODEL), 0);
}

static void t_a_book_says_nothing_about_a_login(ctest_t *test) {
    const keyring_choice *choice = &keyring_bench_state()->choice;
    CHECK(test, open_with_fresh_values(1));
    CHECK_EQ_U64(test, stale_after_lock(6, ALL_THREE), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_of(LOGIN), 0);
    CHECK(test, keyring_bench_copy(6, 2));
    CHECK_EQ_U64(test, keyring_safety_of(keyring_bench_key(MODEL), choice), KEYRING_COPIED);
    CHECK_EQ_U64(test, keyring_safety_of(keyring_bench_key(LOGIN), choice), KEYRING_NOT_KNOWN);
    CHECK_EQ_U64(test, keyring_bench_key(LOGIN)->in_book, 0);
    CHECK_EQ_U64(test, keyring_bench_key(LOGIN)->copies, 0);
    CHECK(test, keyring_bench_change(LOGIN, 5, KEYRING_REMOVED));
    CHECK_EQ_U64(test, keyring_safety_of(keyring_bench_key(LOGIN), choice), KEYRING_NO_VALUE);
}

static bool use_up_the_numbers(uint32_t until) {
    bool good = keyring_bench_open_ready();
    for (uint16_t opener = 4; good && opener <= until; opener++) {
        good = come_in((NEW_ONES + opener) & UINT16_MAX) == ACTS_DONE && keyring_bench_take_out(opener, KEYRING_GONE) == ACTS_DONE;
    }
    return good;
}

static void t_without_a_free_number_a_machine_is_refused_in_words(ctest_t *test) {
    keyring_opener_asked wish = keyring_bench_asking(KEYRING_MACHINE, 9, 0);
    CHECK(test, use_up_the_numbers(KEYRING_OPENERS_MOST));
    CHECK_EQ_U64(test, keyring_bench_state()->openers.count, 3);
    CHECK_EQ_U64(test, door_now(), KEYRING_DOOR_NO_NUMBER);
    CHECK(test, strstr(keyring_door_text(door_now()), "until the book is locked without them") != NULL);
    CHECK(test, keyring_bench_ask(&wish, 9));
    CHECK_EQ_U64(test, keyring_bench_count(KEYRING_BENCH_ACT_ASKED), 0);
    CHECK(test, keyring_bench_lock(wanted_number(), ALL_THREE));
    CHECK_EQ_U64(test, door_now(), KEYRING_DOOR_OPEN);
    CHECK_EQ_U64(test, come_in(9), ACTS_DONE);
    CHECK_EQ_U64(test, keyring_bench_opener(4)->machine, 9);
}

static void t_the_last_number_goes_to_the_first_of_two(ctest_t *test) {
    keyring_opener_asked wish = keyring_bench_asking(KEYRING_MACHINE, 9, 0);
    keyring_opener_asked other = keyring_bench_asking(KEYRING_MACHINE, 10, 0);
    acts_accepted yes;
    acts_accepted other_yes;
    CHECK(test, use_up_the_numbers(KEYRING_OPENERS_MOST - 1));
    CHECK_EQ_U64(test, door_now(), KEYRING_DOOR_OPEN);
    CHECK(test, keyring_bench_ask(&wish, 9));
    CHECK(test, keyring_bench_yes(&yes));
    CHECK(test, keyring_bench_ask(&other, 10));
    CHECK(test, keyring_bench_yes(&other_yes));
    CHECK_EQ_U64(test, keyring_bench_agree(&yes), ACTS_DONE);
    CHECK_EQ_U64(test, keyring_bench_agree(&other_yes), ACTS_FAILED);
    CHECK_EQ_U64(test, keyring_bench_state()->openers.count, 4);
}

static void t_a_full_list_is_refused_in_words(ctest_t *test) {
    CHECK(test, keyring_bench_open_ready());
    for (uint16_t machine = 3; machine < KEYRING_OPENERS_MOST; machine++) CHECK_EQ_U64(test, come_in(machine + NEW_ONES), ACTS_DONE);
    CHECK_EQ_U64(test, door_now(), KEYRING_DOOR_FULL);
    CHECK(test, strstr(keyring_door_text(door_now()), "32 openers") != NULL);
}

CTEST_SUITE("keyring_numbers", {"a_late_lock_for_a_stolen_machine_marks_the_new_value", t_a_late_lock_for_a_stolen_machine_marks_the_new_value},
            {"a_number_is_free_after_a_lock_without_it", t_a_number_is_free_after_a_lock_without_it},
            {"a_lock_that_still_names_it_frees_no_number", t_a_lock_that_still_names_it_frees_no_number},
            {"an_older_book_told_late_marks_too", t_an_older_book_told_late_marks_too},
            {"a_removed_key_is_marked_by_an_older_book", t_a_removed_key_is_marked_by_an_older_book},
            {"a_removed_key_is_marked_by_the_second_of_two_late_locks", t_a_removed_key_is_marked_by_the_second_of_two_late_locks},
            {"a_book_says_nothing_about_a_login", t_a_book_says_nothing_about_a_login},
            {"without_a_free_number_a_machine_is_refused_in_words", t_without_a_free_number_a_machine_is_refused_in_words},
            {"the_last_number_goes_to_the_first_of_two", t_the_last_number_goes_to_the_first_of_two},
            {"a_full_list_is_refused_in_words", t_a_full_list_is_refused_in_words})
