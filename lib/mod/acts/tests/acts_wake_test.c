#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/acts/tests/acts_bench.h"

enum { ANNA = ACTS_BENCH_ANNA, HOUR_S = ACTS_BENCH_HOUR_S, TEN_MINUTES_S = 600, UNKNOWN_S = 60 };

static const int64_t second = ACTS_BENCH_SECOND;

static uint64_t ask_until(uint64_t reference, int64_t lasts_us) {
    acts_asked event = acts_bench_question(ACTS_DELETE, ACTS_PART_APPLICATION, reference);
    event.until_us = acts_bench_t0 + lasts_us;
    return acts_bench_ask(&event);
}

static bool judged_with_an_owner(void) {
    return acts_bench_open(true) && acts_bench_add_person(ANNA, true, 2);
}

static void t_a_question_asks_for_the_clock(ctest_t *test) {
    CHECK(test, judged_with_an_owner());
    CHECK_EQ_U64(test, acts_bench_wake_s(), 0);
    CHECK(test, ask_until(1, acts_bench_week_us) != 0u);
    CHECK_EQ_U64(test, acts_bench_wake_s(), HOUR_S);
    CHECK(test, ask_until(2, acts_bench_week_us) != 0u);
    CHECK_EQ_U64(test, evtest_wake_count(&acts_bench_kit()->bench), 0);
    CHECK(test, ask_until(3, 9 * second) != 0u);
    CHECK_EQ_U64(test, acts_bench_wake_s(), 9);
}

static void t_a_yes_asks_for_the_clock_in_ten_minutes(ctest_t *test) {
    uint64_t act;
    CHECK(test, judged_with_an_owner());
    act = ask_until(1, acts_bench_week_us);
    CHECK(test, acts_bench_agree(act, ANNA, acts_bench_t0) && acts_bench_agreed(act));
    CHECK_EQ_U64(test, acts_bench_wake_s(), TEN_MINUTES_S);
}

static void t_the_clock_is_asked_for_the_second_of_the_end(ctest_t *test) {
    CHECK(test, judged_with_an_owner() && ask_until(1, 5 * second + 1) != 0u);
    CHECK_EQ_U64(test, acts_bench_wake_s(), 6);
    CHECK(test, acts_bench_tick(acts_bench_t0 + 5 * second));
    CHECK_EQ_U64(test, acts_bench_waiting()->count, 1);
    CHECK_EQ_U64(test, acts_bench_wake_s(), 1);
    CHECK(test, acts_bench_tick(acts_bench_t0 + 6 * second));
    CHECK_EQ_U64(test, acts_bench_waiting()->count, 0);
    CHECK_EQ_U64(test, acts_bench_wake_s(), 0);
}

static void t_an_unknown_time_ends_nothing(ctest_t *test) {
    CHECK(test, judged_with_an_owner() && ask_until(1, second) != 0u);
    CHECK(test, acts_bench_tick(INT64_MIN));
    CHECK_EQ_U64(test, acts_bench_waiting()->count, 1);
    CHECK_EQ_U64(test, acts_bench_wake_s(), UNKNOWN_S);
}

static void t_a_start_asks_for_the_clock_again(ctest_t *test) {
    CHECK(test, judged_with_an_owner() && ask_until(1, acts_bench_week_us) != 0u);
    CHECK_EQ_I64(test, evtest_kit_start(acts_bench_kit(), 2, acts_bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_wake_count(&acts_bench_kit()->bench), 1);
    CHECK_EQ_U64(test, acts_bench_wake_s(), HOUR_S);
}

static void t_the_probe_names_the_clock_and_its_wake(ctest_t *test) {
    CHECK(test, strcmp(acts_clock_probe.selector, "acts.clock") == 0);
    CHECK_EQ_U64(test, acts_clock_probe.wake_offset, offsetof(acts_clock, wake_s));
    CHECK(test, acts_clock_probe.need == acts_need_view);
}

CTEST_SUITE("acts_wake", {"a_question_asks_for_the_clock", t_a_question_asks_for_the_clock},
            {"a_yes_asks_for_the_clock_in_ten_minutes", t_a_yes_asks_for_the_clock_in_ten_minutes},
            {"the_clock_is_asked_for_the_second_of_the_end", t_the_clock_is_asked_for_the_second_of_the_end},
            {"an_unknown_time_ends_nothing", t_an_unknown_time_ends_nothing},
            {"a_start_asks_for_the_clock_again", t_a_start_asks_for_the_clock_again},
            {"the_probe_names_the_clock_and_its_wake", t_the_probe_names_the_clock_and_its_wake})
