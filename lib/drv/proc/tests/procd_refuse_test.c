#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/proc/tests/kit.h"

enum { LONG_CWD_BYTES = 300, ECHO_NAME_BYTES = 4 };

static unsigned char long_request[PROC_START_WANTED_BYTES + ECHO_NAME_BYTES + LONG_CWD_BYTES];

static uint8_t refusal_of(uint64_t run_id) {
    proc_start_refused refused;
    return procd_kit_copy(KIT_IN_REFUSED, run_id, &refused, sizeof refused) ? refused.reason : 0u;
}

static bool asked(uint64_t run_id, uint8_t choice) {
    return procd_kit_ask(run_id, choice, KIT_WALL_MS) && procd_kit_turns(KIT_CYCLE_TURNS) == DRVLOOP_OK;
}

static void t_requests_outside_the_rows_are_refused(ctest_t *test) {
    CHECK(test, procd_kit_ready());
    CHECK(test, asked(20u, KIT_NOPE));
    CHECK(test, asked(21u, KIT_BAD_CWD));
    CHECK(test, asked(22u, KIT_CRED));
    CHECK(test, asked(23u, KIT_BAD_UINT));
    CHECK(test, asked(24u, KIT_MISSING));
    CHECK_EQ_U64(test, refusal_of(20u), PROC_REFUSED_NOT_ALLOWED);
    CHECK_EQ_U64(test, refusal_of(21u), PROC_REFUSED_BAD_CWD);
    CHECK_EQ_U64(test, refusal_of(22u), PROC_REFUSED_BAD_ARGS);
    CHECK_EQ_U64(test, refusal_of(23u), PROC_REFUSED_BAD_ARGS);
    CHECK_EQ_U64(test, refusal_of(24u), PROC_REFUSED_EXEC_FAILED);
    CHECK_EQ_U64(test, procd_kit_count(KIT_IN_STARTED), 0u);
    CHECK_EQ_U64(test, simproc_starts(&procd_kit.world, "/sim/bin/missing"), 0u);
    CHECK_EQ_U64(test, procd_kit.opens, 1u);
    CHECK_EQ_U64(test, procd_kit.closes, 1u);
    CHECK_EQ_U64(test, procd_get_counts(&procd_kit.driver).refused, 5u);
    CHECK_EQ_U64(test, procd_active(&procd_kit.driver), 0u);
    CHECK_EQ_U64(test, simproc_open_fds(&procd_kit.world), 0u);
}

static void t_a_fifth_run_is_refused_at_the_limit(ctest_t *test) {
    CHECK(test, procd_kit_ready());
    for (uint64_t run_id = 30u; run_id < 34u; run_id++) {
        CHECK(test, procd_kit_started(run_id, KIT_HANG, KIT_WALL_MS));
    }
    CHECK(test, asked(34u, KIT_HANG));
    CHECK_EQ_U64(test, refusal_of(34u), PROC_REFUSED_AT_LIMIT);
    CHECK_EQ_U64(test, procd_active(&procd_kit.driver), 4u);
    CHECK_EQ_U64(test, procd_kit_count(KIT_IN_STARTED), 4u);
    CHECK_EQ_U64(test, simproc_starts(&procd_kit.world, "/sim/bin/hang"), 4u);
}

static void t_the_driver_idles_without_runs(ctest_t *test) {
    CHECK(test, procd_kit_ready());
    drv port = procd_driver(&procd_kit.driver);
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), UINT32_MAX);
    CHECK(test, procd_kit_started(40u, KIT_HANG, KIT_WALL_MS));
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), 50u);
    CHECK(test, procd_kit_kill(40u, 0u));
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK(test, procd_kit_find(KIT_IN_KILLED, 40u) != NULL);
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), UINT32_MAX);
}

static void t_a_kill_for_an_unknown_run_changes_nothing(ctest_t *test) {
    CHECK(test, procd_kit_ready());
    uint32_t before = procd_kit_state()->total;
    CHECK(test, procd_kit_kill(99u, 0u));
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK_EQ_U64(test, procd_get_counts(&procd_kit.driver).kills_ignored, 1u);
    CHECK_EQ_U64(test, procd_kit_state()->total, before);
}

static void t_the_report_lists_the_pipes_and_the_pidfd(ctest_t *test) {
    drv_watch watches[PROCD_WATCHES];
    CHECK(test, procd_kit_ready());
    CHECK(test, procd_kit_started(50u, KIT_HANG, KIT_WALL_MS));
    procd_kit.driver.config.watches = true;
    drv port = procd_driver(&procd_kit.driver);
    CHECK(test, port.ops->report != NULL);
    if (port.ops->report == NULL) return;
    CHECK_EQ_U64(test, port.ops->report(port.self, watches, PROCD_WATCHES), 3u);
    CHECK_EQ_U64(test, watches[0].interest, DRV_WATCH_READ);
    CHECK(test, watches[0].descriptor >= SIMPROC_FIRST_FD);
    CHECK_EQ_U64(test, port.ops->report(port.self, watches, 2u), 2u);
    CHECK(test, procd_kit_kill(50u, 0u));
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK_EQ_U64(test, port.ops->report(port.self, watches, PROCD_WATCHES), 0u);
}

static void t_a_cwd_longer_than_the_catalog_allows_is_refused(ctest_t *test) {
    proc_start_wanted fixed = {.starts = 1u, .run_id = 80u, .wall_limit_ms = 1000u, .program_bytes = ECHO_NAME_BYTES,
                               .cwd_bytes = LONG_CWD_BYTES};
    proc_start_refused refused;
    CHECK(test, procd_kit_ready());
    memcpy(long_request, &fixed, sizeof fixed);
    memcpy(long_request + sizeof fixed, "echo", ECHO_NAME_BYTES);
    memset(long_request + sizeof fixed + ECHO_NAME_BYTES, 'a', LONG_CWD_BYTES);
    CHECK(test, procd_kit_deliver(KIT_OUT_START, long_request, sizeof long_request, false) != 0u);
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK(test, procd_kit_copy(KIT_IN_REFUSED, 80u, &refused, sizeof refused));
    CHECK_EQ_U64(test, refused.reason, PROC_REFUSED_BAD_CWD);
    CHECK_EQ_U64(test, procd_active(&procd_kit.driver), 0u);
    CHECK_EQ_U64(test, procd_kit.opens, 0u);
}

CTEST_SUITE("procd_refuse",
            {"requests_outside_the_rows_are_refused", t_requests_outside_the_rows_are_refused},
            {"a_fifth_run_is_refused_at_the_limit", t_a_fifth_run_is_refused_at_the_limit},
            {"the_driver_idles_without_runs", t_the_driver_idles_without_runs},
            {"a_kill_for_an_unknown_run_changes_nothing", t_a_kill_for_an_unknown_run_changes_nothing},
            {"the_report_lists_the_pipes_and_the_pidfd", t_the_report_lists_the_pipes_and_the_pidfd},
            {"a_cwd_longer_than_the_catalog_allows_is_refused", t_a_cwd_longer_than_the_catalog_allows_is_refused})
