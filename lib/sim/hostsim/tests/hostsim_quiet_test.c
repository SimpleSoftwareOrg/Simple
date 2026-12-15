#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/asked.h"
#include "lib/sim/hostsim/tests/wake.h"

enum { FAR_S = 3600, NEAR_S = 1, SECOND_MS = 1000 };

static int asked_settle(wake_plan plan, asked_plan asked) {
    wake_given = plan;
    asked_given = asked;
    if (!wake_init() || hostsim_start(&wake_sim) != HOSTSIM_RUNNING) return HOSTSIM_CRASHED;
    return hostsim_settle(&wake_sim);
}

static uint32_t due_now(void) {
    return drvclock_due(&wake_sim.memory.clock, 0);
}

static void t_a_pending_wake_keeps_the_system_from_being_quiet(ctest_t *test) {
    CHECK_EQ_I64(test, asked_settle((wake_plan){0}, (asked_plan){.period_s = NEAR_S}), HOSTSIM_NOT_QUIET);
    CHECK(test, asked_desk.acts > 2);
    CHECK(test, due_now() != 0);
    CHECK_EQ_U64(test, hostsim_stop(&wake_sim), ROOT_EXIT_OK);
}

static void t_without_wakes_the_same_system_is_quiet(ctest_t *test) {
    CHECK_EQ_I64(test, asked_settle((wake_plan){0}, (asked_plan){0}), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, asked_desk.acts, 0);
    CHECK_EQ_U64(test, due_now(), 0);
    CHECK_EQ_U64(test, hostsim_stop(&wake_sim), ROOT_EXIT_OK);
}

static void t_a_wake_that_is_not_yet_due_does_not_keep_it_busy(ctest_t *test) {
    uint64_t began;
    CHECK_EQ_I64(test, asked_settle((wake_plan){0}, (asked_plan){0}), HOSTSIM_RUNNING);
    began = hostsim_now(&wake_sim);
    CHECK_EQ_U64(test, hostsim_stop(&wake_sim), ROOT_EXIT_OK);
    CHECK_EQ_I64(test, asked_settle((wake_plan){0}, (asked_plan){.period_s = FAR_S}), HOSTSIM_RUNNING);
    CHECK(test, hostsim_now(&wake_sim) - began < SECOND_MS);
    CHECK_EQ_U64(test, due_now(), hostsim_second(&wake_sim) + FAR_S - 1u);
    CHECK_EQ_U64(test, asked_desk.acts, 0);
    CHECK_EQ_U64(test, hostsim_stop(&wake_sim), ROOT_EXIT_OK);
}

static void t_a_refusal_to_the_clock_delays_the_quiet(ctest_t *test) {
    uint64_t plain_ms;
    uint32_t owed_s;
    CHECK_EQ_I64(test, asked_settle((wake_plan){0}, (asked_plan){.owed = 1}), HOSTSIM_RUNNING);
    plain_ms = hostsim_now(&wake_sim);
    owed_s = hostsim_second(&wake_sim);
    CHECK_EQ_U64(test, hostsim_stop(&wake_sim), ROOT_EXIT_OK);
    CHECK_EQ_I64(test, asked_settle((wake_plan){.refuse = true, .refuse_at_s = owed_s}, (asked_plan){.owed = 1}),
                 HOSTSIM_RUNNING);
    CHECK(test, hostsim_now(&wake_sim) > plain_ms);
    CHECK_EQ_U64(test, due_now(), 0);
    CHECK_EQ_U64(test, hostsim_stop(&wake_sim), ROOT_EXIT_OK);
}

CTEST_SUITE("hostsim_quiet",
            {"a_pending_wake_keeps_the_system_from_being_quiet", t_a_pending_wake_keeps_the_system_from_being_quiet},
            {"without_wakes_the_same_system_is_quiet", t_without_wakes_the_same_system_is_quiet},
            {"a_wake_that_is_not_yet_due_does_not_keep_it_busy", t_a_wake_that_is_not_yet_due_does_not_keep_it_busy},
            {"a_refusal_to_the_clock_delays_the_quiet", t_a_refusal_to_the_clock_delays_the_quiet})
