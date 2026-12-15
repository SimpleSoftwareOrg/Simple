#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/bank/payreq/tests/payreq_bench.h"

enum { LATER_S = BENCH_NOW_S + 2 * BENCH_DAY_S, HOUR_S = 3600, MICROS = 1000000 };

static bool raised_and_waiting(void) {
    return payreq_bench_open() && bench_open_due(payreq_bench_today()) == 1 && payreq_bench_tick(LATER_S) == EVTEST_OK &&
           payreq_bench_raised_about(BANK_NOTIFY_PAYMENT_OVERDUE, 1) && payreq_bench_raises()->wake_s == HOUR_S;
}

static void t_every_lifted_input_asks_a_wake_in_a_second(ctest_t *test) {
    for (uint16_t index = 0; index < payreq_bench_lift_count(); index++) {
        CHECK(test, raised_and_waiting());
        CHECK_EQ_I64(test, payreq_bench_lift(index, (int64_t)LATER_S * MICROS), EVTEST_OK);
        CHECK_EQ_U64(test, payreq_bench_raises()->wake_s, 1);
    }
}

static void t_a_second_lifted_input_asks_nothing_more(ctest_t *test) {
    CHECK(test, raised_and_waiting());
    CHECK_EQ_I64(test, payreq_bench_lift(0, (int64_t)LATER_S * MICROS), EVTEST_OK);
    for (uint16_t index = 1; index < payreq_bench_lift_count(); index++) {
        CHECK_EQ_I64(test, payreq_bench_lift(index, (int64_t)LATER_S * MICROS), EVTEST_OK);
        CHECK_EQ_U64(test, payreq_bench_raises()->wake_s, 1);
    }
}

CTEST_SUITE("payreq_lift",
            {"every_lifted_input_asks_a_wake_in_a_second", t_every_lifted_input_asks_a_wake_in_a_second},
            {"a_second_lifted_input_asks_nothing_more", t_a_second_lifted_input_asks_nothing_more})
