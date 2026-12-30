#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/passkeys/tests/passkeys_bench.h"

enum { ANNA = 1, BEN = 2, ANNAS_KEY = 1, BENS_KEY = 2, MANY = 16 };

static const int64_t second = PASSKEYS_BENCH_SECOND;

static bool opened_with_two_people(void) {
    return passkeys_bench_open(false) && passkeys_bench_add(ANNAS_KEY, ANNA) && passkeys_bench_add(BENS_KEY, BEN);
}

static int64_t end_of(uint32_t session) {
    const passkeys_session *row = passkeys_session_of(passkeys_bench_sessions(), session);
    return row == NULL ? 0 : row->until_us;
}

static void t_a_session_ends_after_thirty_days(ctest_t *test) {
    int64_t end = passkeys_bench_t0 + passkeys_bench_month_us;
    CHECK(test, opened_with_two_people());
    CHECK(test, passkeys_bench_sign_in(1, ANNAS_KEY, passkeys_bench_t0));
    CHECK(test, passkeys_bench_tick(end - second));
    CHECK(test, passkeys_bench_signed_in(1));
    CHECK(test, passkeys_session_good(&passkeys_bench_sessions()->rows[0], end - 1));
    CHECK(test, !passkeys_session_good(&passkeys_bench_sessions()->rows[0], end));
    CHECK_EQ_U64(test, passkeys_bench_wake_s(), 1);
    CHECK(test, passkeys_bench_tick(end));
    CHECK(test, !passkeys_bench_signed_in(1));
    CHECK_EQ_U64(test, passkeys_bench_said(1), PASSKEYS_LATE);
}

static void t_a_session_never_lasts_longer_than_thirty_days(ctest_t *test) {
    int64_t end = passkeys_bench_t0 + passkeys_bench_month_us;
    CHECK(test, opened_with_two_people());
    CHECK(test, passkeys_bench_sign_in_until(1, ANNAS_KEY, passkeys_bench_t0, INT64_MAX));
    CHECK_EQ_I64(test, end_of(1), end);
    CHECK(test, passkeys_bench_keep(1, INT64_MAX, passkeys_bench_t0 + second));
    CHECK_EQ_I64(test, end_of(1), end + second);
}

static void t_a_kept_day_never_moves_the_end_back(ctest_t *test) {
    int64_t end = passkeys_bench_t0 + passkeys_bench_month_us;
    int64_t later = passkeys_bench_t0 + passkeys_bench_day_us;
    CHECK(test, opened_with_two_people());
    CHECK(test, passkeys_bench_sign_in(1, ANNAS_KEY, passkeys_bench_t0));
    CHECK(test, passkeys_bench_keep(1, end + passkeys_bench_day_us, later));
    CHECK_EQ_I64(test, end_of(1), end + passkeys_bench_day_us);
    CHECK(test, passkeys_bench_keep(1, end + passkeys_bench_day_us, later));
    CHECK_EQ_I64(test, end_of(1), end + passkeys_bench_day_us);
    CHECK(test, passkeys_bench_keep(1, end, later + second));
    CHECK_EQ_I64(test, end_of(1), end + passkeys_bench_day_us);
}

static void t_a_session_that_is_over_is_not_kept(ctest_t *test) {
    int64_t end = passkeys_bench_t0 + passkeys_bench_month_us;
    CHECK(test, opened_with_two_people());
    CHECK(test, passkeys_bench_sign_in(1, ANNAS_KEY, passkeys_bench_t0));
    CHECK(test, passkeys_bench_keep(1, end + passkeys_bench_day_us, end));
    CHECK_EQ_I64(test, end_of(1), end);
    CHECK(test, passkeys_bench_keep(1, end + passkeys_bench_day_us, INT64_MIN));
    CHECK_EQ_I64(test, end_of(1), end);
    CHECK(test, passkeys_bench_end(1, PASSKEYS_SIGNED_OUT));
    CHECK(test, passkeys_bench_keep(1, end + passkeys_bench_day_us, passkeys_bench_t0));
    CHECK(test, !passkeys_bench_signed_in(1));
}

static void t_the_17th_session_of_one_person_ends_their_own_oldest(ctest_t *test) {
    CHECK(test, opened_with_two_people());
    CHECK(test, passkeys_bench_sign_in(1, BENS_KEY, passkeys_bench_t0));
    for (uint32_t index = 0; index < MANY; index++) {
        CHECK(test, passkeys_bench_sign_in(index + 2u, ANNAS_KEY, passkeys_bench_t0));
        CHECK_EQ_U64(test, passkeys_bench_count(PASSKEYS_BENCH_ENDED), 0);
    }
    CHECK(test, passkeys_bench_sign_in(MANY + 2, ANNAS_KEY, passkeys_bench_t0));
    CHECK_EQ_U64(test, passkeys_bench_count(PASSKEYS_BENCH_ENDED), 1);
    CHECK_EQ_U64(test, passkeys_bench_said(2), PASSKEYS_PUSHED_OUT);
    CHECK(test, !passkeys_bench_signed_in(2));
    CHECK(test, passkeys_bench_signed_in(1));
    CHECK(test, passkeys_bench_signed_in(3));
    CHECK_EQ_U64(test, passkeys_sessions_of(passkeys_bench_sessions(), ANNA), MANY);
}

static bool full_of_sessions(void) {
    if (!passkeys_bench_open(false)) return false;
    for (uint32_t person = 1; person <= PASSKEYS_SESSIONS_MOST / MANY + 1; person++) {
        if (!passkeys_bench_add(person, person)) return false;
    }
    for (uint32_t index = 0; index < PASSKEYS_SESSIONS_MOST; index++) {
        if (!passkeys_bench_sign_in(index + 1u, index / MANY + 1u, passkeys_bench_t0)) return false;
    }
    return passkeys_bench_sessions()->count == PASSKEYS_SESSIONS_MOST;
}

static void t_the_513th_session_pushes_nobody_else_out(ctest_t *test) {
    uint32_t newcomer = PASSKEYS_SESSIONS_MOST / MANY + 1;
    CHECK(test, full_of_sessions());
    CHECK_EQ_I64(test, passkeys_may_open(passkeys_bench_sessions(), newcomer), PASSKEYS_ALL_FULL);
    CHECK(test, passkeys_bench_sign_in_until(1000, newcomer, passkeys_bench_t0, passkeys_bench_t0 + second));
    CHECK(test, !passkeys_bench_signed_in(1000));
    CHECK_EQ_U64(test, passkeys_bench_sessions()->count, PASSKEYS_SESSIONS_MOST);
    CHECK_EQ_U64(test, passkeys_bench_count(PASSKEYS_BENCH_ENDED), 0);
    CHECK(test, passkeys_bench_end(1, PASSKEYS_SIGNED_OUT) && passkeys_bench_sign_in(1001, newcomer, passkeys_bench_t0));
    CHECK(test, passkeys_bench_sign_in(1002, 1, passkeys_bench_t0));
    CHECK_EQ_U64(test, passkeys_bench_said(2), PASSKEYS_PUSHED_OUT);
    CHECK_EQ_U64(test, passkeys_bench_sessions()->count, PASSKEYS_SESSIONS_MOST);
}

static void t_all_sessions_that_end_together_are_ended(ctest_t *test) {
    int64_t end = passkeys_bench_t0 + passkeys_bench_month_us;
    CHECK(test, full_of_sessions());
    for (uint32_t tick = 0; tick < PASSKEYS_SESSIONS_MOST / EV_MAX_MOST; tick++) {
        CHECK_EQ_U64(test, passkeys_bench_sessions()->count, PASSKEYS_SESSIONS_MOST - tick * EV_MAX_MOST);
        CHECK(test, passkeys_bench_tick(end + tick * second));
        CHECK_EQ_U64(test, passkeys_bench_count(PASSKEYS_BENCH_ENDED), EV_MAX_MOST);
    }
    CHECK_EQ_U64(test, passkeys_bench_sessions()->count, 0);
    CHECK_EQ_U64(test, passkeys_bench_wake_s(), 0);
}

static bool not_opened(uint32_t session, int64_t time_us, int64_t until_us) {
    return passkeys_bench_sign_in_until(session, ANNAS_KEY, time_us, until_us) && !passkeys_bench_signed_in(session);
}

static void t_a_session_without_a_time_or_with_an_old_number_is_not_opened(ctest_t *test) {
    int64_t now = passkeys_bench_t0;
    CHECK(test, opened_with_two_people());
    CHECK(test, passkeys_bench_sign_in(5, ANNAS_KEY, now));
    CHECK(test, not_opened(6, INT64_MIN, now));
    CHECK(test, not_opened(7, now, now));
    CHECK(test, not_opened(7, now, now + second));
    CHECK(test, not_opened(4, now, now + second));
    CHECK_EQ_U64(test, passkeys_bench_sessions()->last, 7);
    CHECK(test, passkeys_bench_signed_in(5));
}

static void t_a_person_ends_one_own_session_or_all_others(ctest_t *test) {
    CHECK(test, opened_with_two_people());
    for (uint32_t session = 1; session <= 3; session++) CHECK(test, passkeys_bench_sign_in(session, ANNAS_KEY, passkeys_bench_t0));
    CHECK(test, passkeys_bench_sign_in(4, BENS_KEY, passkeys_bench_t0));
    const passkeys_sessions *sessions = passkeys_bench_sessions();
    const passkeys_session *own = passkeys_session_of(sessions, 2);
    CHECK_EQ_I64(test, passkeys_may_end(sessions, ANNA, 1), PASSKEYS_ALLOWED);
    CHECK_EQ_I64(test, passkeys_may_end(sessions, ANNA, 4), PASSKEYS_NOT_THEIRS);
    CHECK_EQ_I64(test, passkeys_may_end(sessions, ANNA, 9), PASSKEYS_NOT_THEIRS);
    CHECK_EQ_U64(test, passkeys_other_session(sessions, own, 0), 1);
    CHECK_EQ_U64(test, passkeys_other_session(sessions, own, 1), 3);
    CHECK_EQ_U64(test, passkeys_other_session(sessions, own, 2), 0);
    CHECK(test, passkeys_bench_end(1, PASSKEYS_ENDED_FROM_OTHER) && !passkeys_bench_signed_in(1));
    CHECK(test, passkeys_bench_signed_in(2) && passkeys_bench_signed_in(3) && passkeys_bench_signed_in(4));
}

CTEST_SUITE("passkeys_sessions", {"a_session_ends_after_thirty_days", t_a_session_ends_after_thirty_days},
            {"a_session_never_lasts_longer_than_thirty_days", t_a_session_never_lasts_longer_than_thirty_days},
            {"a_kept_day_never_moves_the_end_back", t_a_kept_day_never_moves_the_end_back},
            {"a_session_that_is_over_is_not_kept", t_a_session_that_is_over_is_not_kept},
            {"the_17th_session_of_one_person_ends_their_own_oldest", t_the_17th_session_of_one_person_ends_their_own_oldest},
            {"the_513th_session_pushes_nobody_else_out", t_the_513th_session_pushes_nobody_else_out},
            {"all_sessions_that_end_together_are_ended", t_all_sessions_that_end_together_are_ended},
            {"a_session_without_a_time_or_with_an_old_number_is_not_opened",
             t_a_session_without_a_time_or_with_an_old_number_is_not_opened},
            {"a_person_ends_one_own_session_or_all_others", t_a_person_ends_one_own_session_or_all_others})
