#include "ctest/ctest.h"
#include "lib/drv/rootload/src/rootload_internal.h"
#include "lib/sim/simclock/simclock.h"

enum { BEGAN_MS = 5000, REST_MS = 100000, STOPPED_AFTER = 7, NEVER = 1000000 };

static simclock_t sim;
static uint32_t naps;
static uint32_t stopped_after;
static uint64_t clear_from_ms;

static void nap(uint32_t milliseconds) {
    naps++;
    simclock_advance(&sim, milliseconds);
}

static bool is_stopping(void *context) {
    (void)context;
    return naps >= stopped_after;
}

static bool is_clear(void) {
    const ports_clock_t clock = simclock_port(&sim);
    return clock.ops->now_ms(clock.ctx) >= clear_from_ms;
}

static bool was_cleared;

static uint64_t rested_until(uint64_t from_ms) {
    root_world world = {.stopping = is_stopping};
    const rootload_rest rest = {.world = &world, .sleep = nap, .until_ms = BEGAN_MS + REST_MS};
    naps = 0;
    simclock_init(&sim, from_ms);
    world.mono = simclock_port(&sim);
    was_cleared = false;
    while (!was_cleared && rootload_rest_looks(&rest)) was_cleared = is_clear();
    return world.mono.ops->now_ms(world.mono.ctx);
}

static void t_a_short_life_lasts_as_long_as_ordered(ctest_t *test) {
    stopped_after = NEVER;
    clear_from_ms = UINT64_MAX;
    CHECK_EQ_U64(test, rested_until(BEGAN_MS), BEGAN_MS + REST_MS);
    CHECK_EQ_U64(test, rested_until(BEGAN_MS + 77), BEGAN_MS + REST_MS);
}

static void t_a_long_life_ends_at_once(ctest_t *test) {
    stopped_after = NEVER;
    CHECK_EQ_U64(test, rested_until(BEGAN_MS + REST_MS + 1), BEGAN_MS + REST_MS + 1);
    CHECK_EQ_U64(test, naps, 0);
}

static void t_the_rest_ends_when_the_trouble_is_over(ctest_t *test) {
    stopped_after = NEVER;
    clear_from_ms = BEGAN_MS + 3 * ROOTLOAD_LOOK_MS + 1;
    CHECK_EQ_U64(test, rested_until(BEGAN_MS), BEGAN_MS + 4 * ROOTLOAD_LOOK_MS);
    CHECK(test, was_cleared);
}

static void t_a_stop_ends_the_rest(ctest_t *test) {
    stopped_after = STOPPED_AFTER;
    clear_from_ms = UINT64_MAX;
    CHECK_EQ_U64(test, rested_until(BEGAN_MS), BEGAN_MS + STOPPED_AFTER * ROOTLOAD_NAP_MS);
    CHECK(test, !was_cleared);
}

CTEST_SUITE("rootload_rest",
            {"a_short_life_lasts_as_long_as_ordered", t_a_short_life_lasts_as_long_as_ordered},
            {"a_long_life_ends_at_once", t_a_long_life_ends_at_once},
            {"the_rest_ends_when_the_trouble_is_over", t_the_rest_ends_when_the_trouble_is_over},
            {"a_stop_ends_the_rest", t_a_stop_ends_the_rest})
