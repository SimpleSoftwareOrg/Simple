#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/need.h"

enum { WAIT_S = 60, LONG_WAIT_S = 3001 };

static const evtest_idle_clock idle_clock = {.time_us = NEED_TIME, .tick_kind = NEED_TICK, .wake_kind = NEED_WAKE};
static evtest_kit kit;

static evtest_idle idle_of(uint32_t mode, uint32_t due_s, const evtest_need_config *config) {
    if (!need_open_with(&kit, config)) return EVTEST_IDLE_STEP;
    need_mode = mode;
    if (need_step_due(&kit, due_s, 0) != EVTEST_OK) return EVTEST_IDLE_STEP;
    return evtest_kit_idle(&kit, &idle_clock);
}

static void t_a_wait_with_a_mark_starts_at_the_next_tick(ctest_t *test) {
    CHECK_EQ_U64(test, idle_of(NEED_MODE_TICK_FRESH, WAIT_S, &need_config), EVTEST_IDLE_OK);
    CHECK_EQ_U64(test, need_state_of(&kit)->expired, 1u);
    CHECK_EQ_U64(test, idle_of(NEED_MODE_TICK_FRESH, WAIT_S, NULL), EVTEST_IDLE_OK);
}

static void t_a_wait_without_a_mark_ends_early(ctest_t *test) {
    CHECK_EQ_U64(test, idle_of(NEED_MODE_TICK_RINGS, WAIT_S, &need_config), EVTEST_IDLE_EARLY);
    CHECK_EQ_U64(test, idle_of(NEED_MODE_TICK_RINGS, WAIT_S, NULL), EVTEST_IDLE_EARLY);
}

static void t_a_wait_that_never_ends_is_told(ctest_t *test) {
    CHECK_EQ_U64(test, idle_of(NEED_MODE_TICK_FRESH, 0, &need_config), EVTEST_IDLE_ENDLESS);
    CHECK_EQ_U64(test, idle_of(NEED_MODE_TICK_FRESH, LONG_WAIT_S, NULL), EVTEST_IDLE_ENDLESS);
}

static void t_a_step_that_fails_is_told(ctest_t *test) {
    static const evtest_idle_clock other = {.time_us = NEED_TIME, .tick_kind = NEED_WORK, .wake_kind = NEED_WAKE};
    CHECK_EQ_U64(test, idle_of(NEED_MODE_TICK_SILENT, LONG_WAIT_S, &need_config), EVTEST_IDLE_STEP);
    CHECK(test, need_open_plain(&kit));
    CHECK_EQ_U64(test, evtest_kit_idle(&kit, &other), EVTEST_IDLE_STEP);
    CHECK_EQ_U64(test, evtest_kit_idle(NULL, &idle_clock), EVTEST_IDLE_STEP);
    CHECK_EQ_U64(test, evtest_kit_idle(&kit, NULL), EVTEST_IDLE_STEP);
}

CTEST_SUITE("evtest_kit_idle",
            {"a_wait_with_a_mark_starts_at_the_next_tick", t_a_wait_with_a_mark_starts_at_the_next_tick},
            {"a_wait_without_a_mark_ends_early", t_a_wait_without_a_mark_ends_early},
            {"a_wait_that_never_ends_is_told", t_a_wait_that_never_ends_is_told},
            {"a_step_that_fails_is_told", t_a_step_that_fails_is_told})
