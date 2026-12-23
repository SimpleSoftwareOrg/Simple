#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/tests/kit.h"
#include "ctest/ctest.h"

enum { STEP_MS = 100, READY_STEPS = 600, AFTER_MS = 200000 };

static const char LIST_ARGUMENTS[] = "\"action\":\"list\"";

static uint32_t lines_that_are(const char *text) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < hostsim_line_count(&clubd_kit_sim); index++) {
        if (strcmp(hostsim_line_at(&clubd_kit_sim, index)->text, text) == 0) found++;
    }
    return found;
}

static bool run_to_ready(void) {
    for (uint32_t step = 0; step < READY_STEPS && lines_that_are("ready") == 0; step++) {
        if (hostsim_run_for(&clubd_kit_sim, STEP_MS) != HOSTSIM_RUNNING) return false;
    }
    return lines_that_are("ready") != 0;
}

static uint32_t call_now(void) {
    uint32_t client = clubd_kit_tool(hostsim_now(&clubd_kit_sim), "people", LIST_ARGUMENTS);
    return clubd_kit_quiet() ? client : 0;
}

static bool started(void) {
    return kit_ready(NULL) && hostsim_serve_keys(&clubd_kit_sim) == 1 && hostsim_start(&clubd_kit_sim) == HOSTSIM_RUNNING;
}

static uint32_t call_at_once(void) {
    uint32_t client = clubd_kit_tool(hostsim_now(&clubd_kit_sim), "people", LIST_ARGUMENTS);
    return hostsim_run_for(&clubd_kit_sim, STEP_MS) == HOSTSIM_RUNNING ? client : 0;
}

static void t_a_new_state_says_ready_once_the_table_is_declared(ctest_t *test) {
    CHECK(test, started());
    CHECK_EQ_U64(test, kit_said("serving http://"), 1);
    CHECK_EQ_U64(test, lines_that_are("ready"), 0);
    CHECK_EQ_U64(test, clubd_kit_status_of(call_at_once()), 503);
    CHECK(test, run_to_ready());
    CHECK_EQ_U64(test, clubd_kit_status_of(call_now()), 200);
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, AFTER_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, lines_that_are("ready"), 1);
    CHECK_EQ_U64(test, kit_said("not ready"), 0);
    CHECK(test, clubd_kit_stopped());
}

static void t_a_declared_state_is_ready_right_after_serving(ctest_t *test) {
    CHECK(test, clubd_kit_serving());
    CHECK(test, run_to_ready());
    CHECK(test, clubd_kit_stopped());
    CHECK_EQ_I64(test, hostsim_start(&clubd_kit_sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, lines_that_are("ready"), 2);
    CHECK_EQ_U64(test, clubd_kit_status_of(call_now()), 200);
    CHECK(test, clubd_kit_stopped());
}

CTEST_SUITE("clubd_ready",
            {"a_new_state_says_ready_once_the_table_is_declared", t_a_new_state_says_ready_once_the_table_is_declared},
            {"a_declared_state_is_ready_right_after_serving", t_a_declared_state_is_ready_right_after_serving})
