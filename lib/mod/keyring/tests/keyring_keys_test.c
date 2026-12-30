#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/keyring/tests/keyring_bench.h"

enum { MODEL = 1, MAIL = 2, UNKNOWN = 30, LOGIN = 40, ALL_THREE = 7, WAY_OUT = 3, CALLS = 4 };

static keyring_safety safety_of(uint16_t key) {
    return keyring_safety_of(keyring_bench_key(key), &keyring_bench_state()->choice);
}

static bool lock_and_copy(uint64_t number, uint16_t machine) {
    return keyring_bench_lock(number, ALL_THREE) && keyring_bench_copy(number, machine);
}

static uint32_t safety_after_copy(uint64_t number, uint16_t machine) {
    return keyring_bench_copy(number, machine) ? safety_of(MODEL) : UINT32_MAX;
}

static void t_a_key_on_one_machine_only_is_not_done(ctest_t *test) {
    CHECK(test, keyring_bench_open_ready());
    CHECK(test, keyring_bench_change(MODEL, 1, KEYRING_SET));
    CHECK_EQ_U64(test, safety_of(MODEL), KEYRING_HERE_ONLY);
    CHECK(test, keyring_bench_lock(5, ALL_THREE));
    CHECK_EQ_U64(test, safety_of(MODEL), KEYRING_HERE_ONLY);
    CHECK_EQ_U64(test, safety_after_copy(5, 2), KEYRING_COPIED);
    CHECK(test, keyring_bench_change(MODEL, 2, KEYRING_SET));
    CHECK_EQ_U64(test, safety_of(MODEL), KEYRING_HERE_ONLY);
    CHECK_EQ_U64(test, safety_after_copy(5, 3), KEYRING_HERE_ONLY);
    CHECK(test, keyring_bench_lock(6, ALL_THREE));
    CHECK_EQ_U64(test, safety_after_copy(5, 3), KEYRING_HERE_ONLY);
    CHECK_EQ_U64(test, safety_after_copy(6, 3), KEYRING_COPIED);
    CHECK(test, keyring_bench_change(MODEL, 3, KEYRING_REMOVED));
    CHECK_EQ_U64(test, safety_of(MODEL), KEYRING_NO_VALUE);
}

static void t_a_copy_counts_once_for_each_machine(ctest_t *test) {
    keyring_choice two = {.copies_wanted = 2};
    CHECK(test, keyring_bench_open_ready());
    CHECK(test, keyring_bench_change(MODEL, 1, KEYRING_SET));
    CHECK(test, lock_and_copy(5, 2));
    CHECK(test, keyring_bench_copy(5, 2));
    CHECK_EQ_U64(test, keyring_bench_key(MODEL)->copies, 1);
    CHECK_EQ_U64(test, keyring_safety_of(keyring_bench_key(MODEL), &two), KEYRING_HERE_ONLY);
    CHECK(test, keyring_bench_copy(5, 4));
    CHECK_EQ_U64(test, keyring_bench_key(MODEL)->copies, 2);
    CHECK_EQ_U64(test, keyring_safety_of(keyring_bench_key(MODEL), &two), KEYRING_COPIED);
    CHECK(test, lock_and_copy(6, 2));
    CHECK_EQ_U64(test, keyring_bench_key(MODEL)->copies, 2);
    CHECK_EQ_U64(test, keyring_bench_state()->book.machine_count, 1);
}

static void t_a_copy_of_another_book_does_not_count(ctest_t *test) {
    keyring_book_copied other = {.number = 5, .machine = 2, .digest = {1}};
    CHECK(test, keyring_bench_open_ready());
    CHECK(test, keyring_bench_change(MODEL, 1, KEYRING_SET));
    CHECK(test, keyring_bench_lock(5, ALL_THREE));
    CHECK(test, keyring_bench_step(KEYRING_BENCH_COPIED, &other, sizeof other));
    CHECK_EQ_U64(test, safety_of(MODEL), KEYRING_HERE_ONLY);
    CHECK(test, keyring_bench_copy(5, 2));
    CHECK_EQ_U64(test, safety_of(MODEL), KEYRING_COPIED);
}

static void t_an_old_lock_told_late_brings_no_key_into_the_book(ctest_t *test) {
    CHECK(test, keyring_bench_open_ready());
    CHECK(test, keyring_bench_lock(5, ALL_THREE));
    CHECK(test, keyring_bench_change(MODEL, 1, KEYRING_SET));
    CHECK(test, keyring_bench_lock(4, ALL_THREE));
    CHECK(test, keyring_bench_copy(5, 2));
    CHECK_EQ_U64(test, safety_of(MODEL), KEYRING_HERE_ONLY);
    CHECK_EQ_U64(test, keyring_bench_state()->book.number, 5);
    CHECK(test, keyring_bench_lock(5, ALL_THREE));
    CHECK(test, keyring_bench_copy(5, 3));
    CHECK_EQ_U64(test, safety_of(MODEL), KEYRING_HERE_ONLY);
    CHECK(test, lock_and_copy(6, 2));
    CHECK_EQ_U64(test, safety_of(MODEL), KEYRING_COPIED);
}

static void t_a_lock_told_twice_brings_no_key_into_the_book(ctest_t *test) {
    CHECK(test, keyring_bench_open_ready());
    CHECK(test, keyring_bench_change(MODEL, 1, KEYRING_SET));
    CHECK(test, lock_and_copy(5, 2));
    CHECK_EQ_U64(test, safety_of(MODEL), KEYRING_COPIED);
    CHECK(test, keyring_bench_change(MODEL, 2, KEYRING_SET));
    CHECK(test, lock_and_copy(5, 2));
    CHECK_EQ_U64(test, safety_of(MODEL), KEYRING_HERE_ONLY);
    CHECK_EQ_U64(test, keyring_bench_state()->book.machine_count, 1);
    CHECK_EQ_U64(test, safety_after_copy(5, 3), KEYRING_HERE_ONLY);
    CHECK(test, lock_and_copy(6, 2));
    CHECK_EQ_U64(test, safety_of(MODEL), KEYRING_COPIED);
}

static void t_an_application_on_one_machine_says_so(ctest_t *test) {
    CHECK(test, keyring_bench_open_alone());
    CHECK(test, keyring_bench_change(MODEL, 1, KEYRING_SET));
    CHECK_EQ_U64(test, safety_of(MODEL), KEYRING_ALONE_BY_CHOICE);
    CHECK(test, keyring_bench_start(2));
    CHECK_EQ_U64(test, safety_of(MODEL), KEYRING_ALONE_BY_CHOICE);
}

static const keyring_use *use_at(uint16_t key, uint32_t place) {
    return &keyring_bench_key(key)->uses[place];
}

static bool open_with_two_versions(void) {
    return keyring_bench_open_ready() && keyring_bench_change(MODEL, 1, KEYRING_SET) && keyring_bench_change(MODEL, 2, KEYRING_SET);
}

static void t_the_last_use_is_shown_for_each_place(ctest_t *test) {
    int64_t noon = keyring_bench_t0;
    CHECK(test, open_with_two_versions());
    CHECK(test, keyring_bench_use(MODEL, WAY_OUT, 2, noon + 50));
    CHECK(test, keyring_bench_use(MODEL, CALLS, 1, noon + 70));
    CHECK(test, keyring_bench_use(MODEL, WAY_OUT, 1, noon + 40));
    CHECK_EQ_I64(test, use_at(MODEL, WAY_OUT)->last_us, noon + 50);
    CHECK_EQ_U64(test, use_at(MODEL, WAY_OUT)->version, 2);
    CHECK_EQ_U64(test, use_at(MODEL, WAY_OUT)->times, 4);
    CHECK_EQ_I64(test, use_at(MODEL, CALLS)->last_us, noon + 70);
    CHECK_EQ_U64(test, use_at(MODEL, CALLS)->version, 1);
    CHECK(test, keyring_bench_use(MODEL, WAY_OUT, 1, noon + 50));
    CHECK_EQ_U64(test, use_at(MODEL, WAY_OUT)->version, 2);
}

static void t_a_use_without_a_place_or_a_key_is_left_out(ctest_t *test) {
    CHECK(test, open_with_two_versions());
    CHECK(test, keyring_bench_use(MODEL, KEYRING_PLACES_MOST, 1, keyring_bench_t0));
    CHECK(test, keyring_bench_use(UNKNOWN, 0, 1, keyring_bench_t0));
    CHECK_EQ_U64(test, keyring_bench_state()->keys.count, 1);
    CHECK(test, keyring_bench_use(MODEL, WAY_OUT, 2, keyring_bench_t0));
    CHECK(test, keyring_bench_change(MODEL, 3, KEYRING_SET));
    CHECK_EQ_U64(test, use_at(MODEL, WAY_OUT)->version, 2);
}

static void t_the_start_compares_with_the_book(ctest_t *test) {
    const keyring_keys *keys = &keyring_bench_state()->keys;
    CHECK(test, keyring_bench_open_ready());
    CHECK(test, keyring_bench_change(MODEL, 5, KEYRING_SET));
    CHECK_EQ_U64(test, keyring_at_start(keys, MODEL, 5), KEYRING_START_SAME);
    CHECK_EQ_U64(test, keyring_at_start(keys, MODEL, 6), KEYRING_START_FOUND);
    CHECK_EQ_U64(test, keyring_at_start(keys, MODEL, 4), KEYRING_START_MISSING);
    CHECK_EQ_U64(test, keyring_at_start(keys, MODEL, 0), KEYRING_START_MISSING);
    CHECK_EQ_U64(test, keyring_at_start(keys, MAIL, 1), KEYRING_START_FOUND);
    CHECK_EQ_U64(test, keyring_at_start(keys, MAIL, 0), KEYRING_START_SAME);
    CHECK(test, keyring_bench_change(MODEL, 0, KEYRING_MISSING_AT_START));
    CHECK_EQ_U64(test, keyring_at_start(keys, MODEL, 0), KEYRING_START_SAME);
    CHECK_EQ_U64(test, keyring_at_start(keys, MODEL, 4), KEYRING_START_FOUND);
    CHECK(test, keyring_bench_change(MODEL, 4, KEYRING_FOUND_AT_START));
    CHECK_EQ_U64(test, keyring_at_start(keys, MODEL, 4), KEYRING_START_SAME);
    CHECK(test, keyring_bench_change(MAIL, 0, KEYRING_MISSING_AT_START));
    CHECK_EQ_U64(test, keys->count, 1);
}

static void t_there_is_room_for_32_keys_and_32_logins(ctest_t *test) {
    CHECK(test, keyring_bench_open_ready());
    for (uint16_t key = 1; key <= KEYRING_KEYS_MOST; key++) CHECK(test, keyring_bench_change(key, 1, KEYRING_SET));
    CHECK_EQ_U64(test, keyring_bench_state()->keys.count, KEYRING_KEYS_MOST);
    CHECK(test, keyring_bench_change(KEYRING_KEYS_MOST + 1, 1, KEYRING_SET));
    CHECK_EQ_U64(test, keyring_bench_state()->keys.count, KEYRING_KEYS_MOST);
    CHECK_EQ_U64(test, keyring_bench_take_out(1, KEYRING_STOLEN), ACTS_DONE);
    CHECK_EQ_U64(test, keyring_bench_count(KEYRING_BENCH_KEY_STALE), KEYRING_KEYS_MOST);
    CHECK(test, keyring_bench_open_ready());
    for (uint16_t key = LOGIN; key <= LOGIN + 32; key++) CHECK(test, keyring_bench_change(key, 1, KEYRING_SET));
    CHECK_EQ_U64(test, keyring_bench_state()->keys.count, 32);
}

static bool open_with_32_keys(void) {
    bool good = keyring_bench_open_ready();
    for (uint16_t key = 1; good && key <= 32; key++) good = keyring_bench_change(key, 1, KEYRING_SET);
    return good;
}

static uint32_t version_of_a_new_key(uint16_t key) {
    keyring_key_changed event = keyring_bench_changing(key, 1, KEYRING_SET);
    event.form = KEYRING_KEY;
    return keyring_bench_change_with(&event) ? keyring_bench_key(key)->version : UINT32_MAX;
}

static void t_a_new_key_takes_the_place_of_a_removed_one(ctest_t *test) {
    CHECK(test, open_with_32_keys());
    CHECK_EQ_U64(test, version_of_a_new_key(99), 0);
    CHECK(test, keyring_bench_change(MAIL, 2, KEYRING_REMOVED));
    CHECK(test, keyring_bench_change(MODEL, 2, KEYRING_REMOVED));
    CHECK_EQ_U64(test, version_of_a_new_key(99), 1);
    CHECK_EQ_U64(test, keyring_bench_key(MAIL)->key, 0);
    CHECK_EQ_U64(test, keyring_bench_key(MODEL)->key, MODEL);
}

static void t_a_key_that_was_ever_stale_keeps_its_place(ctest_t *test) {
    CHECK(test, open_with_32_keys());
    CHECK(test, keyring_bench_change(MODEL, 2, KEYRING_REMOVED));
    CHECK_EQ_U64(test, keyring_bench_take_out(1, KEYRING_GONE), ACTS_DONE);
    CHECK_EQ_U64(test, keyring_bench_key(MODEL)->stale, KEYRING_GONE);
    CHECK_EQ_U64(test, version_of_a_new_key(98), 0);
    CHECK(test, keyring_bench_change(MODEL, 3, KEYRING_SET));
    CHECK(test, keyring_bench_change(MODEL, 4, KEYRING_REMOVED));
    CHECK_EQ_U64(test, keyring_bench_key(MODEL)->stale, 0);
    CHECK_EQ_U64(test, version_of_a_new_key(98), 0);
}

static void t_the_first_removed_goes_first_when_the_clock_was_set_back(ctest_t *test) {
    keyring_key_changed event = keyring_bench_changing(99, 1, KEYRING_SET);
    event.form = KEYRING_KEY;
    CHECK(test, keyring_bench_open_ready());
    for (uint16_t key = 1; key <= 32; key++) CHECK(test, keyring_bench_change(key, 1, KEYRING_SET));
    CHECK(test, keyring_bench_change(MAIL, 2, KEYRING_REMOVED));
    keyring_bench_at(keyring_bench_now() - KEYRING_BENCH_SECOND);
    CHECK(test, keyring_bench_change(MODEL, 2, KEYRING_REMOVED));
    CHECK(test, keyring_bench_change_with(&event));
    CHECK_EQ_U64(test, keyring_bench_key(99)->version, 1);
    CHECK_EQ_U64(test, keyring_bench_key(MAIL)->key, 0);
    CHECK_EQ_U64(test, keyring_bench_key(MODEL)->key, MODEL);
}

static void t_a_name_sealed_for_somebody_else_is_refused(ctest_t *test) {
    keyring_key_changed event = keyring_bench_changing(MODEL, 1, KEYRING_SET);
    keyring_key_changed login = keyring_bench_changing(MODEL, 2, KEYRING_SET);
    event.name_held = KEYRING_SEALED;
    event.whose = 4;
    event.seal_key = 5;
    CHECK(test, keyring_bench_open_ready());
    CHECK(test, keyring_bench_change_with(&event));
    CHECK_EQ_U64(test, keyring_bench_state()->keys.count, 0);
    event.seal_key = 4;
    CHECK(test, keyring_bench_change_with(&event));
    CHECK_EQ_U64(test, keyring_bench_state()->keys.count, 1);
    CHECK(test, memcmp(keyring_bench_key(MODEL)->name, "model", 5) == 0);
    CHECK_EQ_U64(test, keyring_bench_key(MODEL)->name_bytes, 5);
    login.form = KEYRING_LOGIN;
    CHECK(test, keyring_bench_change_with(&login));
    CHECK_EQ_U64(test, keyring_bench_key(MODEL)->version, 1);
}

CTEST_SUITE("keyring_keys", {"a_key_on_one_machine_only_is_not_done", t_a_key_on_one_machine_only_is_not_done},
            {"a_copy_counts_once_for_each_machine", t_a_copy_counts_once_for_each_machine},
            {"a_copy_of_another_book_does_not_count", t_a_copy_of_another_book_does_not_count},
            {"an_old_lock_told_late_brings_no_key_into_the_book", t_an_old_lock_told_late_brings_no_key_into_the_book},
            {"a_lock_told_twice_brings_no_key_into_the_book", t_a_lock_told_twice_brings_no_key_into_the_book},
            {"an_application_on_one_machine_says_so", t_an_application_on_one_machine_says_so},
            {"the_last_use_is_shown_for_each_place", t_the_last_use_is_shown_for_each_place},
            {"a_use_without_a_place_or_a_key_is_left_out", t_a_use_without_a_place_or_a_key_is_left_out},
            {"the_start_compares_with_the_book", t_the_start_compares_with_the_book},
            {"there_is_room_for_32_keys_and_32_logins", t_there_is_room_for_32_keys_and_32_logins},
            {"a_new_key_takes_the_place_of_a_removed_one", t_a_new_key_takes_the_place_of_a_removed_one},
            {"a_key_that_was_ever_stale_keeps_its_place", t_a_key_that_was_ever_stale_keeps_its_place},
            {"the_first_removed_goes_first_when_the_clock_was_set_back", t_the_first_removed_goes_first_when_the_clock_was_set_back},
            {"a_name_sealed_for_somebody_else_is_refused", t_a_name_sealed_for_somebody_else_is_refused})
