#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/watch/tests/watch_bench.h"

enum { HOUR_S = 3600 };

static bool raised_and_waiting(void) {
    return watch_bench_open() && bench_overdue() == 1 && watch_bench_tick(BENCH_NOW_S) == EVTEST_OK &&
           bench_raised_about(1) && watch_bench_raises()->wake_s == HOUR_S;
}

static void t_every_lifted_input_asks_a_wake_in_a_second(ctest_t *test) {
    for (uint16_t index = 0; index < watch_bench_lift_count(); index++) {
        CHECK(test, raised_and_waiting());
        CHECK_EQ_I64(test, watch_bench_lift(index, watch_bench_us(BENCH_NOW_S)), EVTEST_OK);
        CHECK_EQ_U64(test, watch_bench_raises()->wake_s, 1);
    }
}

static void t_a_second_lifted_input_asks_nothing_more(ctest_t *test) {
    CHECK(test, raised_and_waiting());
    CHECK_EQ_I64(test, watch_bench_lift(0, watch_bench_us(BENCH_NOW_S)), EVTEST_OK);
    for (uint16_t index = 1; index < watch_bench_lift_count(); index++) {
        CHECK_EQ_I64(test, watch_bench_lift(index, watch_bench_us(BENCH_NOW_S)), EVTEST_OK);
        CHECK_EQ_U64(test, watch_bench_raises()->wake_s, 1);
    }
}

CTEST_SUITE("watch_lift",
            {"every_lifted_input_asks_a_wake_in_a_second", t_every_lifted_input_asks_a_wake_in_a_second},
            {"a_second_lifted_input_asks_nothing_more", t_a_second_lifted_input_asks_nothing_more})
