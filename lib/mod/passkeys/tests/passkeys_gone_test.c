#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/passkeys/tests/passkeys_bench.h"

enum { ANNA = 1, BEN = 2, PHONE = 1, LAPTOP = 2, BENS_KEY = 3 };

static passkeys_state before;

static bool signed_in_everywhere(void) {
    int64_t now = passkeys_bench_t0;
    return passkeys_bench_open(false) && passkeys_bench_add(PHONE, ANNA) && passkeys_bench_add(LAPTOP, ANNA) &&
           passkeys_bench_add(BENS_KEY, BEN) && passkeys_bench_sign_in(1, PHONE, now) &&
           passkeys_bench_sign_in(2, LAPTOP, now) && passkeys_bench_sign_in(3, PHONE, now) &&
           passkeys_bench_sign_in(4, BENS_KEY, now);
}

static bool has_key(uint32_t key) {
    return passkeys_key_of(passkeys_bench_keys(), key) != NULL;
}

static void t_a_removed_passkey_ends_its_sessions_in_the_same_step(ctest_t *test) {
    CHECK(test, signed_in_everywhere());
    CHECK(test, passkeys_bench_remove(PHONE, ANNA, PASSKEYS_REMOVED_BY_HAND));
    CHECK(test, !has_key(PHONE) && has_key(LAPTOP) && has_key(BENS_KEY));
    CHECK(test, !passkeys_bench_signed_in(1) && !passkeys_bench_signed_in(3));
    CHECK(test, passkeys_bench_signed_in(2) && passkeys_bench_signed_in(4));
    CHECK_EQ_U64(test, passkeys_bench_count(PASSKEYS_BENCH_ENDED), 2);
    CHECK_EQ_U64(test, passkeys_bench_said(1), PASSKEYS_KEY_GONE);
    CHECK_EQ_U64(test, passkeys_bench_said(3), PASSKEYS_KEY_GONE);
}

static void t_a_removed_person_is_out_in_the_same_step(ctest_t *test) {
    CHECK(test, signed_in_everywhere());
    CHECK(test, passkeys_bench_remove_person(ANNA));
    CHECK(test, !has_key(PHONE) && !has_key(LAPTOP) && has_key(BENS_KEY));
    CHECK_EQ_U64(test, passkeys_bench_sessions()->count, 1);
    CHECK(test, passkeys_bench_signed_in(4));
    CHECK_EQ_U64(test, passkeys_bench_count(PASSKEYS_BENCH_ENDED), 3);
    CHECK_EQ_U64(test, passkeys_bench_count(PASSKEYS_BENCH_REMOVED), 2);
    CHECK_EQ_U64(test, passkeys_bench_said(2), PASSKEYS_PERSON_GONE);
    CHECK(test, passkeys_bench_remove_person(ANNA));
    CHECK_EQ_U64(test, evtest_output_count(&passkeys_bench_kit()->bench), 0);
}

static bool full_person(void) {
    if (!passkeys_bench_open(false)) return false;
    for (uint32_t key = 1; key <= PASSKEYS_KEYS_PER_PERSON; key++) {
        if (!passkeys_bench_add(key, ANNA)) return false;
    }
    for (uint32_t session = 1; session <= PASSKEYS_SESSIONS_PER_PERSON; session++) {
        if (!passkeys_bench_sign_in(session, 1, passkeys_bench_t0)) return false;
    }
    return true;
}

static void t_a_full_person_goes_in_one_step(ctest_t *test) {
    CHECK(test, full_person());
    CHECK(test, passkeys_bench_remove_person(ANNA));
    CHECK_EQ_U64(test, passkeys_bench_keys()->count, 0);
    CHECK_EQ_U64(test, passkeys_bench_sessions()->count, 0);
    CHECK(test, full_person());
    CHECK(test, passkeys_bench_remove(1, ANNA, PASSKEYS_REMOVED_BY_HAND));
    CHECK_EQ_U64(test, passkeys_bench_sessions()->count, 0);
}

static void t_a_sign_in_with_a_removed_passkey_ends_at_once(ctest_t *test) {
    CHECK(test, signed_in_everywhere());
    CHECK(test, passkeys_bench_remove(PHONE, ANNA, PASSKEYS_REMOVED_BY_HAND));
    CHECK(test, passkeys_bench_sign_in_until(5, PHONE, passkeys_bench_t0, passkeys_bench_t0 + passkeys_bench_day_us));
    CHECK(test, !passkeys_bench_signed_in(5));
    CHECK_EQ_U64(test, passkeys_bench_said(5), PASSKEYS_KEY_GONE);
}

static void t_a_sign_in_with_the_passkey_of_somebody_else_ends_at_once(ctest_t *test) {
    passkeys_session_opened event = {.until_us = passkeys_bench_t0 + 1, .session = 5, .person = BEN, .key = PHONE,
                                     .kind = PASSKEYS_WINDOW};
    CHECK(test, signed_in_everywhere());
    CHECK_EQ_I64(test, passkeys_bench_step(PASSKEYS_BENCH_OPENED, &event, sizeof event, passkeys_bench_t0), EVTEST_OK);
    CHECK(test, !passkeys_bench_signed_in(5));
    CHECK_EQ_U64(test, passkeys_bench_said(5), PASSKEYS_KEY_GONE);
    event.session = 4;
    CHECK_EQ_I64(test, passkeys_bench_step(PASSKEYS_BENCH_OPENED, &event, sizeof event, passkeys_bench_t0), EVTEST_OK);
    CHECK(test, passkeys_bench_signed_in(4));
}

static void t_the_last_passkey_stays_until_a_rescue(ctest_t *test) {
    CHECK(test, signed_in_everywhere());
    CHECK(test, passkeys_bench_remove(BENS_KEY, BEN, PASSKEYS_REMOVED_BY_HAND));
    CHECK(test, has_key(BENS_KEY) && passkeys_bench_signed_in(4));
    CHECK(test, passkeys_bench_remove(BENS_KEY, BEN, PASSKEYS_REMOVED_BY_RESCUE));
    CHECK(test, !has_key(BENS_KEY) && !passkeys_bench_signed_in(4));
}

static void t_a_removal_in_the_name_of_another_person_changes_nothing(ctest_t *test) {
    CHECK(test, signed_in_everywhere());
    CHECK(test, passkeys_bench_remove(BENS_KEY, ANNA, PASSKEYS_REMOVED_BY_RESCUE));
    CHECK(test, has_key(BENS_KEY) && passkeys_bench_signed_in(4));
}

static void t_a_restart_gives_the_same_lists(ctest_t *test) {
    CHECK(test, signed_in_everywhere());
    CHECK(test, passkeys_bench_remove(PHONE, ANNA, PASSKEYS_REMOVED_BY_HAND));
    before.keys = *passkeys_bench_keys();
    before.sessions = *passkeys_bench_sessions();
    CHECK_EQ_I64(test, evtest_kit_refold(passkeys_bench_kit()), EVTEST_OK);
    CHECK(test, memcmp(&before.keys, passkeys_bench_keys(), sizeof before.keys) == 0);
    CHECK_EQ_I64(test, evtest_kit_start(passkeys_bench_kit(), 2, passkeys_bench_t0), EVTEST_OK);
    CHECK(test, memcmp(&before.keys, passkeys_bench_keys(), sizeof before.keys) == 0);
    CHECK(test, memcmp(&before.sessions, passkeys_bench_sessions(), sizeof before.sessions) == 0);
}

CTEST_SUITE("passkeys_gone",
            {"a_removed_passkey_ends_its_sessions_in_the_same_step", t_a_removed_passkey_ends_its_sessions_in_the_same_step},
            {"a_removed_person_is_out_in_the_same_step", t_a_removed_person_is_out_in_the_same_step},
            {"a_full_person_goes_in_one_step", t_a_full_person_goes_in_one_step},
            {"a_sign_in_with_a_removed_passkey_ends_at_once", t_a_sign_in_with_a_removed_passkey_ends_at_once},
            {"a_sign_in_with_the_passkey_of_somebody_else_ends_at_once",
             t_a_sign_in_with_the_passkey_of_somebody_else_ends_at_once},
            {"the_last_passkey_stays_until_a_rescue", t_the_last_passkey_stays_until_a_rescue},
            {"a_removal_in_the_name_of_another_person_changes_nothing",
             t_a_removal_in_the_name_of_another_person_changes_nothing},
            {"a_restart_gives_the_same_lists", t_a_restart_gives_the_same_lists})
