#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/proc/tests/kit.h"

static proc_unknown lost;

static uint32_t lost_children(uint64_t run_id) {
    uint32_t count = 0;
    proc_unknown record;
    for (uint32_t nth = 0; procd_kit_unknown_nth(run_id, nth, &record); nth++) {
        if (record.reason != PROC_UNKNOWN_LOST_CHILD) continue;
        lost = record;
        count++;
    }
    return count;
}

static bool crashed_with(uint64_t run_id, uint8_t choice) {
    if (!procd_kit_ready_keyed() || !procd_kit_started(run_id, choice, KIT_WALL_MS)) return false;
    return procd_kit_reopen() && simproc_orphans_alive(&procd_kit.world) == 1u;
}

static uint32_t idle_now(void) {
    drv port = procd_driver(&procd_kit.driver);
    return port.ops->idle_ms(port.self);
}

static uint32_t scans_logged(void) {
    const simproc *world = &procd_kit.world;
    uint32_t count = 0;
    uint32_t stored = world->log_count < SIMPROC_LOG ? world->log_count : SIMPROC_LOG;
    for (uint32_t index = 0; index < stored; index++) {
        count += world->log[index].call == SIMPROC_CALL_SCAN ? 1u : 0u;
    }
    return count;
}

static void t_an_orphan_left_by_a_crash_is_stopped_and_reported(ctest_t *test) {
    CHECK(test, crashed_with(70u, KIT_ESCAPE));
    CHECK_EQ_U64(test, procd_kit.driver.sweep.state, PROCD_SWEEP_PENDING);
    CHECK_EQ_U64(test, idle_now(), 50u);
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK_EQ_U64(test, simproc_orphans_alive(&procd_kit.world), 0u);
    CHECK_EQ_U64(test, procd_kit.driver.sweep.state, PROCD_SWEEP_DONE);
    CHECK_EQ_U64(test, procd_get_counts(&procd_kit.driver).orphans, 1u);
    CHECK_EQ_U64(test, lost_children(70u), 1u);
    CHECK_EQ_U64(test, lost.request_seq, 0u);
    CHECK_EQ_U64(test, lost.request_kind, KIT_OUT_START);
    CHECK_EQ_U64(test, idle_now(), UINT32_MAX);
    CHECK(test, procd_kit_started(71u, KIT_ECHO, KIT_WALL_MS));
}

static void t_a_sticky_orphan_gets_sigkill_after_the_grace(ctest_t *test) {
    CHECK(test, crashed_with(72u, KIT_STICKY));
    CHECK(test, procd_kit_ask(73u, KIT_ECHO, KIT_WALL_MS));
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK_EQ_U64(test, procd_kit.driver.sweep.state, PROCD_SWEEP_TERM);
    procd_kit_advance(4999u);
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK_EQ_U64(test, procd_kit.driver.sweep.state, PROCD_SWEEP_TERM);
    CHECK_EQ_U64(test, simproc_orphans_alive(&procd_kit.world), 1u);
    CHECK(test, procd_kit_find(KIT_IN_STARTED, 73u) == NULL);
    procd_kit_advance(1u);
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK_EQ_U64(test, simproc_orphans_alive(&procd_kit.world), 0u);
    CHECK_EQ_U64(test, procd_kit.driver.sweep.state, PROCD_SWEEP_DONE);
    CHECK(test, procd_kit_find(KIT_IN_STARTED, 73u) != NULL);
    CHECK_EQ_U64(test, lost_children(72u), 1u);
}

static void t_a_stuck_orphan_fails_the_sweep_and_refuses_starts(ctest_t *test) {
    proc_start_refused refused;
    CHECK(test, crashed_with(74u, KIT_STUCK));
    CHECK(test, procd_kit_ask(75u, KIT_ECHO, KIT_WALL_MS));
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    procd_kit_advance(5000u);
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK_EQ_U64(test, procd_kit.driver.sweep.state, PROCD_SWEEP_KILL);
    procd_kit_advance(4999u);
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK_EQ_U64(test, procd_kit.driver.sweep.state, PROCD_SWEEP_KILL);
    CHECK_EQ_U64(test, simproc_orphans_alive(&procd_kit.world), 1u);
    procd_kit_advance(1u);
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK_EQ_U64(test, procd_kit.driver.sweep.state, PROCD_SWEEP_FAILED);
    CHECK(test, procd_kit_copy(KIT_IN_REFUSED, 75u, &refused, sizeof refused));
    CHECK_EQ_U64(test, refused.reason, PROC_REFUSED_AT_LIMIT);
    CHECK_EQ_U64(test, simproc_starts(&procd_kit.world, "/sim/bin/echo"), 0u);
}

static void t_a_failed_scan_fails_the_sweep(ctest_t *test) {
    proc_start_refused refused;
    CHECK(test, procd_kit_ready_keyed());
    simproc_fault_arm(&procd_kit.world, &(simproc_fault){SIMPROC_CALL_SCAN, 0u, EIO});
    CHECK(test, procd_kit_ask(76u, KIT_ECHO, KIT_WALL_MS));
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK_EQ_U64(test, procd_kit.driver.sweep.state, PROCD_SWEEP_FAILED);
    CHECK(test, procd_kit_copy(KIT_IN_REFUSED, 76u, &refused, sizeof refused));
    CHECK_EQ_U64(test, refused.reason, PROC_REFUSED_AT_LIMIT);
    CHECK_EQ_U64(test, simproc_starts(&procd_kit.world, "/sim/bin/echo"), 0u);
    CHECK_EQ_U64(test, procd_get_counts(&procd_kit.driver).orphans, 0u);
}

static void t_a_driver_without_a_key_never_scans(ctest_t *test) {
    CHECK(test, procd_kit_ready());
    CHECK_EQ_U64(test, procd_kit.driver.sweep.state, PROCD_SWEEP_OFF);
    CHECK(test, procd_kit_started(77u, KIT_ECHO, KIT_WALL_MS));
    CHECK_EQ_U64(test, scans_logged(), 0u);
}

CTEST_SUITE("procd_sweep",
            {"an_orphan_left_by_a_crash_is_stopped_and_reported", t_an_orphan_left_by_a_crash_is_stopped_and_reported},
            {"a_sticky_orphan_gets_sigkill_after_the_grace", t_a_sticky_orphan_gets_sigkill_after_the_grace},
            {"a_stuck_orphan_fails_the_sweep_and_refuses_starts", t_a_stuck_orphan_fails_the_sweep_and_refuses_starts},
            {"a_failed_scan_fails_the_sweep", t_a_failed_scan_fails_the_sweep},
            {"a_driver_without_a_key_never_scans", t_a_driver_without_a_key_never_scans})
