#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/labourwatch/tests/labourwatch_bench.h"

enum { HOUR_S = 3600 };

static uint8_t finding[NOTIFY_SUBJECT_BYTES];

static int64_t raised_at_us(void) {
    return labourwatch_bench_us(bench_noon("2026-11-24"));
}

static bool raised_and_waiting(void) {
    bench_finding(BENCH_BEN, "2026-11-21", CONTRACTS_RULE_REST_SHORT, finding);
    return labourwatch_bench_scene() && bench_short_rest() &&
           labourwatch_bench_tick(bench_noon("2026-11-24")) == EVTEST_OK &&
           labourwatch_bench_raised_about(NOTIFY_KIND_LABOUR_FINDING, finding) && bench_raises()->wake_s == HOUR_S;
}

static void t_every_lifted_input_asks_a_wake_in_a_second(ctest_t *test) {
    for (uint16_t index = 0; index < labourwatch_bench_lift_count(); index++) {
        CHECK(test, raised_and_waiting());
        CHECK_EQ_I64(test, labourwatch_bench_lift(index, raised_at_us()), EVTEST_OK);
        CHECK_EQ_U64(test, bench_raises()->wake_s, 1);
    }
}

static void t_a_second_lifted_input_asks_nothing_more(ctest_t *test) {
    CHECK(test, raised_and_waiting());
    CHECK_EQ_I64(test, labourwatch_bench_lift(0, raised_at_us()), EVTEST_OK);
    for (uint16_t index = 1; index < labourwatch_bench_lift_count(); index++) {
        CHECK_EQ_I64(test, labourwatch_bench_lift(index, raised_at_us()), EVTEST_OK);
        CHECK_EQ_U64(test, bench_raises()->wake_s, 1);
    }
}

CTEST_SUITE("labourwatch_lift",
            {"every_lifted_input_asks_a_wake_in_a_second", t_every_lifted_input_asks_a_wake_in_a_second},
            {"a_second_lifted_input_asks_nothing_more", t_a_second_lifted_input_asks_nothing_more})
