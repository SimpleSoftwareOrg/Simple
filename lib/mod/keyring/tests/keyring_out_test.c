#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/keyring/tests/keyring_bench.h"

enum { MODEL = 1, MAIL = 2, OLD = 3, LOGIN = 40, WITHOUT_1 = 6, ALL_THREE = 7, WITH_4 = 15 };

static const int64_t second = KEYRING_BENCH_SECOND;

static bool open_with_keys(void) {
    if (!keyring_bench_open_ready()) return false;
    return keyring_bench_change(MODEL, 1, KEYRING_SET) && keyring_bench_change(MAIL, 2, KEYRING_SET) &&
           keyring_bench_change(LOGIN, 1, KEYRING_SET);
}

static uint32_t stale_of(uint16_t key) {
    return keyring_bench_key(key)->stale;
}

static void t_a_stolen_machine_makes_its_keys_stale(ctest_t *test) {
    keyring_key_stale said = {.why = 0};
    CHECK(test, open_with_keys());
    CHECK_EQ_U64(test, keyring_bench_take_out(1, KEYRING_STOLEN), ACTS_DONE);
    CHECK(test, keyring_bench_opener(1) == NULL);
    CHECK_EQ_U64(test, keyring_bench_count(KEYRING_BENCH_KEY_STALE), 3);
    CHECK(test, keyring_bench_said(KEYRING_BENCH_KEY_STALE, 1, &said, sizeof said));
    CHECK_EQ_U64(test, said.key, MAIL);
    CHECK_EQ_U64(test, said.version, 2);
    CHECK_EQ_U64(test, said.opener, 1);
    CHECK_EQ_U64(test, said.why, KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_of(MODEL), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_of(MAIL), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_of(LOGIN), KEYRING_STOLEN);
    CHECK(test, keyring_bench_change(OLD, 3, KEYRING_SET));
    CHECK_EQ_U64(test, stale_of(OLD), 0);
    CHECK(test, keyring_bench_change(MODEL, 4, KEYRING_SET));
    CHECK_EQ_U64(test, stale_of(MODEL), 0);
    CHECK_EQ_U64(test, stale_of(MAIL), KEYRING_STOLEN);
}

static bool open_with_a_stale_key(void) {
    return open_with_keys() && keyring_bench_take_out(1, KEYRING_GONE) == ACTS_DONE && stale_of(MAIL) == KEYRING_GONE;
}

static void t_only_a_newer_value_makes_a_key_fresh(ctest_t *test) {
    static const keyring_key_changed others[] = {
        {.version = 2, .action = KEYRING_SET},     {.version = 1, .action = KEYRING_SET},
        {.version = 0, .action = KEYRING_SET},     {.version = 5, .action = KEYRING_BACK},
        {.version = 6, .action = KEYRING_RENEWED}, {.version = 7, .action = KEYRING_FOUND_AT_START},
        {.version = 8, .action = KEYRING_REMOVED}, {.version = 0, .action = KEYRING_MISSING_AT_START},
    };
    CHECK(test, open_with_a_stale_key());
    for (uint32_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        CHECK(test, keyring_bench_change(MAIL, others[index].version, others[index].action));
        CHECK_EQ_U64(test, stale_of(MAIL), KEYRING_GONE);
    }
    CHECK(test, evtest_kit_refold(keyring_bench_kit()) == EVTEST_OK);
    CHECK_EQ_U64(test, stale_of(MAIL), KEYRING_GONE);
    CHECK(test, keyring_bench_change(MAIL, 13, KEYRING_SET));
    CHECK_EQ_U64(test, stale_of(MAIL), 0);
}

static void t_stolen_counts_more_than_gone(ctest_t *test) {
    keyring_opener_asked wish = keyring_bench_asking(KEYRING_MACHINE, 9, 0);
    CHECK(test, open_with_a_stale_key());
    CHECK_EQ_U64(test, keyring_bench_let_in(&wish, 9), ACTS_DONE);
    CHECK_EQ_U64(test, keyring_bench_take_out(3, KEYRING_STOLEN), ACTS_DONE);
    CHECK_EQ_U64(test, stale_of(MAIL), KEYRING_STOLEN);
    CHECK_EQ_U64(test, keyring_bench_count(KEYRING_BENCH_KEY_STALE), 3);
}

static void t_an_older_change_told_again_changes_nothing(ctest_t *test) {
    CHECK(test, open_with_a_stale_key());
    CHECK(test, keyring_bench_change(MAIL, 1, KEYRING_SET));
    CHECK_EQ_U64(test, keyring_bench_key(MAIL)->version, 2);
    CHECK(test, keyring_bench_change(MAIL, 2, KEYRING_REMOVED));
    CHECK_EQ_U64(test, keyring_bench_key(MAIL)->action, KEYRING_SET);
}

static void t_an_older_version_after_a_missing_book_stays_stale(ctest_t *test) {
    CHECK(test, open_with_a_stale_key());
    CHECK(test, keyring_bench_change(MAIL, 0, KEYRING_MISSING_AT_START));
    CHECK_EQ_U64(test, keyring_bench_key(MAIL)->version, 0);
    CHECK(test, keyring_bench_change(MAIL, 1, KEYRING_SET));
    CHECK_EQ_U64(test, keyring_bench_key(MAIL)->version, 1);
    CHECK_EQ_U64(test, stale_of(MAIL), KEYRING_GONE);
    CHECK(test, keyring_bench_change(MAIL, 3, KEYRING_SET));
    CHECK_EQ_U64(test, stale_of(MAIL), 0);
}

static void t_the_stolen_value_typed_in_again_stays_stale(ctest_t *test) {
    keyring_key_changed same = keyring_bench_changing(MAIL, 9, KEYRING_SET);
    CHECK(test, open_with_a_stale_key());
    memcpy(same.fingerprint, keyring_bench_key(MAIL)->fingerprint, sizeof same.fingerprint);
    CHECK(test, keyring_bench_change_with(&same));
    CHECK_EQ_U64(test, stale_of(MAIL), KEYRING_GONE);
    CHECK(test, keyring_bench_change(MAIL, 10, KEYRING_REMOVED));
    same.version = 11;
    CHECK(test, keyring_bench_change_with(&same));
    CHECK_EQ_U64(test, stale_of(MAIL), KEYRING_GONE);
    CHECK(test, keyring_bench_change(MAIL, 12, KEYRING_BACK));
    memcpy(same.fingerprint, keyring_bench_key(MAIL)->fingerprint, sizeof same.fingerprint);
    same.version = 13;
    CHECK(test, keyring_bench_change_with(&same));
    CHECK_EQ_U64(test, stale_of(MAIL), KEYRING_GONE);
    memset(same.fingerprint, 0, sizeof same.fingerprint);
    same.version = 14;
    CHECK(test, keyring_bench_change_with(&same));
    CHECK_EQ_U64(test, stale_of(MAIL), KEYRING_GONE);
}

static void t_a_key_that_left_before_the_machine_came_is_not_stale(ctest_t *test) {
    keyring_opener_asked wish = keyring_bench_asking(KEYRING_MACHINE, 9, 0);
    CHECK(test, open_with_keys());
    CHECK(test, keyring_bench_change(MAIL, 3, KEYRING_REMOVED));
    CHECK_EQ_U64(test, keyring_bench_let_in(&wish, 9), ACTS_DONE);
    CHECK(test, keyring_bench_change(MODEL, 4, KEYRING_REMOVED));
    CHECK_EQ_U64(test, keyring_bench_take_out(4, KEYRING_STOLEN), ACTS_DONE);
    CHECK_EQ_U64(test, stale_of(MODEL), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_of(LOGIN), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_of(MAIL), 0);
}

static void t_a_key_that_left_at_an_unknown_time_is_stale(ctest_t *test) {
    int64_t noon = keyring_bench_t0;
    CHECK(test, open_with_keys());
    keyring_bench_at(INT64_MIN);
    CHECK(test, keyring_bench_change(MODEL, 0, KEYRING_MISSING_AT_START));
    CHECK(test, keyring_bench_change(MAIL, 3, KEYRING_REMOVED));
    keyring_bench_at(noon + second);
    CHECK_EQ_U64(test, keyring_bench_take_out(1, KEYRING_STOLEN), ACTS_DONE);
    CHECK_EQ_U64(test, stale_of(MAIL), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_of(MODEL), KEYRING_STOLEN);
    CHECK(test, keyring_bench_change(MODEL, 1, KEYRING_FOUND_AT_START));
    CHECK_EQ_U64(test, stale_of(MODEL), KEYRING_STOLEN);
}

static void t_a_key_that_left_after_the_clock_was_set_back_is_stale(ctest_t *test) {
    CHECK(test, open_with_keys());
    keyring_bench_at(keyring_bench_now() - second);
    CHECK(test, keyring_bench_change(MAIL, 3, KEYRING_REMOVED));
    keyring_bench_at(keyring_bench_now() + 2 * second);
    CHECK_EQ_U64(test, keyring_bench_take_out(1, KEYRING_STOLEN), ACTS_DONE);
    CHECK_EQ_U64(test, stale_of(MAIL), KEYRING_STOLEN);
}

static void t_the_machine_is_out_of_the_next_lock_at_once(ctest_t *test) {
    keyring_book_lock_wanted wanted = {.why = 0};
    CHECK(test, open_with_keys());
    CHECK(test, keyring_bench_lock(5, ALL_THREE));
    CHECK_EQ_U64(test, keyring_bench_take_out(1, KEYRING_STOLEN), ACTS_DONE);
    CHECK(test, keyring_bench_said(KEYRING_BENCH_LOCK_WANTED, 0, &wanted, sizeof wanted));
    CHECK_EQ_U64(test, wanted.openers, WITHOUT_1);
    CHECK_EQ_U64(test, wanted.number, 6);
    CHECK_EQ_U64(test, wanted.why, KEYRING_LOCK_OPENER_OUT);
}

static void t_the_last_machine_stays(ctest_t *test) {
    CHECK(test, open_with_keys());
    CHECK_EQ_U64(test, keyring_bench_take_out(1, KEYRING_GONE), ACTS_DONE);
    CHECK_EQ_U64(test, keyring_bench_take_out(3, KEYRING_STOLEN), ACTS_FAILED);
    CHECK_EQ_U64(test, keyring_bench_state()->openers.count, 2);
    CHECK_EQ_U64(test, keyring_bench_count(KEYRING_BENCH_KEY_STALE), 0);
}

static void t_a_yes_for_one_opener_takes_out_no_other(ctest_t *test) {
    acts_accepted yes;
    keyring_opener_asked wish = keyring_bench_asking(KEYRING_MACHINE, 8, 0);
    CHECK(test, open_with_keys());
    yes = keyring_bench_yes_out(1, KEYRING_GONE);
    CHECK_EQ_U64(test, keyring_bench_take_out(1, KEYRING_GONE), ACTS_DONE);
    CHECK(test, keyring_bench_lock(50, WITHOUT_1));
    keyring_bench_at(keyring_bench_now() + second);
    CHECK_EQ_U64(test, keyring_bench_let_in(&wish, 8), ACTS_DONE);
    CHECK_EQ_U64(test, keyring_bench_opener(1)->machine, 8);
    CHECK_EQ_U64(test, keyring_bench_state()->run.left[0], 0);
    CHECK_EQ_U64(test, keyring_bench_agree(&yes), ACTS_FAILED);
    CHECK(test, keyring_bench_opener(1) != NULL);
}

static void t_the_digest_for_taking_out_has_these_bytes(ctest_t *test) {
    static const keyring_opener opener = {.opener = 3, .added_us = 5};
    static const uint8_t expected[4] = {0x19, 0x4c, 0xe3, 0x96};
    uint8_t digest[ACTS_DIGEST_BYTES];
    CHECK(test, keyring_out_digest(&opener, KEYRING_STOLEN, digest));
    CHECK_EQ_MEM(test, digest, sizeof expected, expected, sizeof expected);
}

static void t_a_stale_key_told_from_outside_changes_nothing(ctest_t *test) {
    keyring_key_stale stale = {.version = 1, .key = MODEL, .opener = 1, .why = KEYRING_STOLEN};
    CHECK(test, open_with_keys());
    CHECK(test, keyring_bench_step(KEYRING_BENCH_KEY_STALE, &stale, sizeof stale));
    CHECK_EQ_U64(test, stale_of(MODEL), 0);
}

static void t_a_key_locked_for_a_machine_that_is_out_is_stale(ctest_t *test) {
    CHECK(test, open_with_keys());
    CHECK(test, keyring_bench_lock(5, ALL_THREE));
    CHECK_EQ_U64(test, keyring_bench_take_out(1, KEYRING_STOLEN), ACTS_DONE);
    CHECK(test, keyring_bench_change(MODEL, 4, KEYRING_SET));
    CHECK_EQ_U64(test, stale_of(MODEL), 0);
    CHECK(test, keyring_bench_lock(6, ALL_THREE));
    CHECK_EQ_U64(test, stale_of(MODEL), KEYRING_STOLEN);
    CHECK_EQ_U64(test, keyring_bench_count(KEYRING_BENCH_KEY_STALE), 1);
    CHECK_EQ_U64(test, keyring_bench_count(KEYRING_BENCH_LOCK_WANTED), 1);
    CHECK(test, keyring_bench_change(MODEL, 5, KEYRING_SET));
    CHECK(test, keyring_bench_lock(7, WITHOUT_1));
    CHECK_EQ_U64(test, stale_of(MODEL), 0);
}

static void t_a_lock_told_twice_makes_no_new_value_stale(ctest_t *test) {
    CHECK(test, open_with_keys());
    CHECK(test, keyring_bench_lock(5, ALL_THREE));
    CHECK_EQ_U64(test, keyring_bench_take_out(1, KEYRING_STOLEN), ACTS_DONE);
    CHECK(test, keyring_bench_change(MODEL, 4, KEYRING_SET));
    CHECK(test, keyring_bench_lock(5, ALL_THREE));
    CHECK_EQ_U64(test, stale_of(MODEL), 0);
    CHECK_EQ_U64(test, keyring_bench_count(KEYRING_BENCH_KEY_STALE), 0);
    CHECK_EQ_U64(test, keyring_bench_count(KEYRING_BENCH_LOCK_WANTED), 0);
}

static void t_a_key_that_left_while_the_book_was_locked_is_stale(ctest_t *test) {
    keyring_opener_asked wish = keyring_bench_asking(KEYRING_MACHINE, 9, 0);
    CHECK(test, open_with_keys());
    CHECK(test, keyring_bench_change(MAIL, 3, KEYRING_REMOVED));
    CHECK_EQ_U64(test, keyring_bench_let_in(&wish, 9), ACTS_DONE);
    CHECK(test, keyring_bench_lock(5, WITH_4));
    CHECK_EQ_U64(test, keyring_bench_take_out(4, KEYRING_STOLEN), ACTS_DONE);
    CHECK(test, keyring_bench_change(MODEL, 4, KEYRING_SET));
    CHECK(test, keyring_bench_change(MODEL, 5, KEYRING_REMOVED));
    CHECK_EQ_U64(test, stale_of(MODEL), 0);
    CHECK(test, keyring_bench_lock(6, WITH_4));
    CHECK_EQ_U64(test, stale_of(MODEL), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_of(MAIL), 0);
}

CTEST_SUITE("keyring_out", {"a_stolen_machine_makes_its_keys_stale", t_a_stolen_machine_makes_its_keys_stale},
            {"only_a_newer_value_makes_a_key_fresh", t_only_a_newer_value_makes_a_key_fresh},
            {"stolen_counts_more_than_gone", t_stolen_counts_more_than_gone},
            {"an_older_change_told_again_changes_nothing", t_an_older_change_told_again_changes_nothing},
            {"an_older_version_after_a_missing_book_stays_stale", t_an_older_version_after_a_missing_book_stays_stale},
            {"the_stolen_value_typed_in_again_stays_stale", t_the_stolen_value_typed_in_again_stays_stale},
            {"a_key_that_left_before_the_machine_came_is_not_stale", t_a_key_that_left_before_the_machine_came_is_not_stale},
            {"a_key_that_left_at_an_unknown_time_is_stale", t_a_key_that_left_at_an_unknown_time_is_stale},
            {"a_key_that_left_after_the_clock_was_set_back_is_stale", t_a_key_that_left_after_the_clock_was_set_back_is_stale},
            {"the_machine_is_out_of_the_next_lock_at_once", t_the_machine_is_out_of_the_next_lock_at_once},
            {"the_last_machine_stays", t_the_last_machine_stays},
            {"a_yes_for_one_opener_takes_out_no_other", t_a_yes_for_one_opener_takes_out_no_other},
            {"the_digest_for_taking_out_has_these_bytes", t_the_digest_for_taking_out_has_these_bytes},
            {"a_stale_key_told_from_outside_changes_nothing", t_a_stale_key_told_from_outside_changes_nothing},
            {"a_key_locked_for_a_machine_that_is_out_is_stale", t_a_key_locked_for_a_machine_that_is_out_is_stale},
            {"a_lock_told_twice_makes_no_new_value_stale", t_a_lock_told_twice_makes_no_new_value_stale},
            {"a_key_that_left_while_the_book_was_locked_is_stale", t_a_key_that_left_while_the_book_was_locked_is_stale})
