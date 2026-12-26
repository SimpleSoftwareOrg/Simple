#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/buildtimes/tests/buildtimes_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { BUILDS = 10000, SEED = 1136, WITHIN_MS = 10000, WAITS = 1000, ENDS = 10500, FAULT_ONE_IN = 16 };

static simrng_t g_random;
static buildtimes_plain g_plain;
static buildtimes_series g_series;

static void begin(void) {
    buildtimes_goal goal = buildtimes_kit_goal();
    goal.within_ms = WITHIN_MS;
    simrng_seed(&g_random, SEED);
    buildtimes_plain_begin(&g_plain, &goal);
    buildtimes_begin(&g_series, &goal, 1);
}

static buildtimes_line random_line(uint64_t at_ms) {
    uint32_t waited_ms = simrng_below(&g_random, WAITS) & UINT32_MAX;
    uint32_t ended_ms = simrng_below(&g_random, ENDS) & UINT32_MAX;
    buildtimes_line line = buildtimes_kit_line(at_ms, ended_ms);
    line.waited_ms = waited_ms;
    line.fault = simrng_below(&g_random, FAULT_ONE_IN) == 0;
    return line;
}

static void check_now(ctest_t *test) {
    buildtimes_answer answer = buildtimes_look(&g_series);
    CHECK(test, buildtimes_plain_agrees(&g_plain, &g_series));
    if (answer.count < BUILDTIMES_ENOUGH) return;
    CHECK(test, (answer.nine_of_ten_ms <= WITHIN_MS) == (answer.state == BUILDTIMES_REACHED));
    CHECK(test, (answer.share_permille >= BUILDTIMES_SHARE_PERMILLE) == (answer.state == BUILDTIMES_REACHED));
}

static void t_ten_thousand_builds_agree_with_a_sorted_list(ctest_t *test) {
    buildtimes_answer answer;
    uint32_t changes = 0;
    begin();
    for (uint32_t build = 1; build <= BUILDS; build++) {
        buildtimes_line line = random_line(build);
        bool before = g_series.missed;
        CHECK_EQ_U64(test, buildtimes_add(&g_series, 1, &line), line.fault ? 0 : 1);
        CHECK(test, buildtimes_plain_add(&g_plain, &line) == !line.fault);
        changes += g_series.missed != before ? 1u : 0u;
        if (build % 10 == 0) check_now(test);
    }
    answer = buildtimes_look(&g_series);
    CHECK_EQ_U64(test, changes, 95);
    CHECK_EQ_U64(test, answer.state, BUILDTIMES_MISSED);
    CHECK_EQ_U64(test, answer.missed_since_ms, 9741);
    CHECK_EQ_U64(test, answer.faults, 595);
    CHECK_EQ_U64(test, answer.count, BUILDTIMES_KEPT);
    CHECK_EQ_U64(test, answer.share_permille, 898);
    CHECK_EQ_U64(test, answer.middle_ms, 5730);
    CHECK_EQ_U64(test, answer.nine_of_ten_ms, 10026);
}

CTEST_SUITE("buildtimes_sorted", {"ten_thousand_builds_agree_with_a_sorted_list", t_ten_thousand_builds_agree_with_a_sorted_list})
