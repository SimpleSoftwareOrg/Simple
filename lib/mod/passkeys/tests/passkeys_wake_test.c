#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/passkeys/tests/passkeys_bench.h"

enum { ANNA = 1, HOUR_S = 3600, UNKNOWN_S = 60 };

static const int64_t second = PASSKEYS_BENCH_SECOND;

static uint32_t wakes(void) {
    return evtest_wake_count(&passkeys_bench_kit()->bench);
}

static bool judged_with_a_session(int64_t lasts_us) {
    return passkeys_bench_open(true) && passkeys_bench_add(1, ANNA) &&
           passkeys_bench_sign_in_until(1, 1, passkeys_bench_t0, passkeys_bench_t0 + lasts_us);
}

static void t_a_sign_in_asks_for_the_clock(ctest_t *test) {
    CHECK(test, passkeys_bench_open(true) && passkeys_bench_add(1, ANNA));
    CHECK_EQ_U64(test, passkeys_bench_wake_s(), 0);
    CHECK(test, passkeys_bench_sign_in(1, 1, passkeys_bench_t0));
    CHECK_EQ_U64(test, passkeys_bench_wake_s(), HOUR_S);
    CHECK(test, passkeys_bench_sign_in(2, 1, passkeys_bench_t0));
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK(test, passkeys_bench_sign_in_until(3, 1, passkeys_bench_t0, passkeys_bench_t0 + 9 * second));
    CHECK_EQ_U64(test, passkeys_bench_wake_s(), 9);
}

static void t_the_clock_is_asked_for_the_second_of_the_end(ctest_t *test) {
    CHECK(test, judged_with_a_session(HOUR_S * second + 5 * second + 1));
    CHECK(test, passkeys_bench_tick(passkeys_bench_t0 + HOUR_S * second));
    CHECK_EQ_U64(test, passkeys_bench_wake_s(), 6);
    CHECK(test, passkeys_bench_tick(passkeys_bench_t0 + (HOUR_S + 5) * second));
    CHECK(test, passkeys_bench_signed_in(1));
    CHECK_EQ_U64(test, passkeys_bench_wake_s(), 1);
    CHECK(test, passkeys_bench_tick(passkeys_bench_t0 + (HOUR_S + 6) * second));
    CHECK(test, !passkeys_bench_signed_in(1));
    CHECK_EQ_U64(test, passkeys_bench_wake_s(), 0);
}

static void t_an_unknown_time_ends_nobody(ctest_t *test) {
    CHECK(test, judged_with_a_session(second));
    CHECK(test, passkeys_bench_tick(INT64_MIN));
    CHECK(test, passkeys_bench_signed_in(1));
    CHECK_EQ_U64(test, passkeys_bench_wake_s(), UNKNOWN_S);
}

static void t_a_start_asks_for_the_clock_again(ctest_t *test) {
    CHECK(test, judged_with_a_session(passkeys_bench_day_us));
    CHECK_EQ_I64(test, evtest_kit_start(passkeys_bench_kit(), 2, passkeys_bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, wakes(), 1);
    CHECK_EQ_U64(test, passkeys_bench_wake_s(), HOUR_S);
    CHECK(test, passkeys_bench_end(1, PASSKEYS_SIGNED_OUT));
    CHECK_EQ_I64(test, evtest_kit_start(passkeys_bench_kit(), 3, passkeys_bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, passkeys_bench_wake_s(), 0);
}

static void t_the_probe_names_the_clock_and_its_wake(ctest_t *test) {
    CHECK(test, strcmp(passkeys_clock_probe.selector, "passkeys.clock") == 0);
    CHECK_EQ_U64(test, passkeys_clock_probe.wake_offset, offsetof(passkeys_clock, wake_s));
    CHECK(test, passkeys_clock_probe.need == passkeys_need_view);
}

CTEST_SUITE("passkeys_wake", {"a_sign_in_asks_for_the_clock", t_a_sign_in_asks_for_the_clock},
            {"the_clock_is_asked_for_the_second_of_the_end", t_the_clock_is_asked_for_the_second_of_the_end},
            {"an_unknown_time_ends_nobody", t_an_unknown_time_ends_nobody},
            {"a_start_asks_for_the_clock_again", t_a_start_asks_for_the_clock_again},
            {"the_probe_names_the_clock_and_its_wake", t_the_probe_names_the_clock_and_its_wake})
