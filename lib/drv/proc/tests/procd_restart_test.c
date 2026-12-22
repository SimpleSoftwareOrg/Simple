#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/proc/tests/kit.h"

enum { CRASH_POINTS = 24, CRASH_TURNS = 4 };

static uint32_t lost_children(uint64_t run_id) {
    uint32_t count = 0;
    proc_unknown record;
    for (uint32_t nth = 0; procd_kit_unknown_nth(run_id, nth, &record); nth++) {
        count += record.reason == PROC_UNKNOWN_LOST_CHILD ? 1u : 0u;
    }
    return count;
}

static void crash_and_reopen(ctest_t *test, uint64_t step) {
    CHECK(test, procd_kit_ready_keyed());
    CHECK(test, procd_kit_ask(70u, KIT_ESCAPE, KIT_WALL_MS));
    CHECK(test, simfs_fault(&procd_kit.event_fs, &(simfs_fault_t){SIMFS_FAULT_DIE, step}));
    (void)procd_kit_turns(CRASH_TURNS);
    CHECK(test, simfs_revive(&procd_kit.event_fs));
    CHECK(test, procd_kit_reopen());
    (void)procd_kit_turns(KIT_CYCLE_TURNS);
}

static void t_every_crash_point_leaves_no_orphan_and_no_second_start(ctest_t *test) {
    uint32_t reported = 0;
    for (uint64_t step = 1; step <= CRASH_POINTS; step++) {
        crash_and_reopen(test, step);
        uint32_t starts = simproc_starts(&procd_kit.world, "/sim/bin/escape");
        CHECK(test, starts <= 1u);
        CHECK_EQ_U64(test, simproc_orphans_alive(&procd_kit.world), 0u);
        CHECK_EQ_U64(test, procd_kit.driver.sweep.state, PROCD_SWEEP_DONE);
        CHECK_EQ_U64(test, lost_children(70u), starts);
        reported += lost_children(70u);
    }
    CHECK(test, reported > 0u);
}

static void t_two_orphans_are_each_reported_once(ctest_t *test) {
    CHECK(test, procd_kit_ready_keyed());
    CHECK(test, procd_kit_started(80u, KIT_ESCAPE, KIT_WALL_MS));
    CHECK(test, procd_kit_started(81u, KIT_STICKY, KIT_WALL_MS));
    CHECK(test, procd_kit_reopen());
    CHECK_EQ_U64(test, simproc_orphans_alive(&procd_kit.world), 2u);
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    procd_kit_advance(5000u);
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK_EQ_U64(test, simproc_orphans_alive(&procd_kit.world), 0u);
    CHECK_EQ_U64(test, procd_kit.driver.sweep.state, PROCD_SWEEP_DONE);
    CHECK_EQ_U64(test, procd_get_counts(&procd_kit.driver).orphans, 2u);
    CHECK_EQ_U64(test, lost_children(80u), 1u);
    CHECK_EQ_U64(test, lost_children(81u), 1u);
}

CTEST_SUITE("procd_restart",
            {"every_crash_point_leaves_no_orphan_and_no_second_start",
             t_every_crash_point_leaves_no_orphan_and_no_second_start},
            {"two_orphans_are_each_reported_once", t_two_orphans_are_each_reported_once})
