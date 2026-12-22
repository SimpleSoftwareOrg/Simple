#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/proc/tests/kit.h"

enum { CRASH_POINTS = 24, CRASH_TURNS = 4 };

static uint32_t crash_once(ctest_t *test, uint64_t step) {
    uint32_t named = 0;
    CHECK(test, procd_kit_ready());
    CHECK(test, procd_kit_ask(120u, KIT_MARKER, KIT_WALL_MS));
    CHECK(test, simfs_fault(&procd_kit.event_fs, &(simfs_fault_t){SIMFS_FAULT_DIE, step}));
    (void)procd_kit_turns(CRASH_TURNS);
    CHECK(test, simfs_revive(&procd_kit.event_fs));
    CHECK(test, procd_kit_reopen());
    (void)procd_kit_turns(KIT_CYCLE_TURNS);
    CHECK(test, procd_kit_outputs_readable(&named));
    return named;
}

static void t_no_event_names_a_missing_blob_at_any_crash_point(ctest_t *test) {
    uint32_t named = 0;
    for (uint64_t step = 1; step <= CRASH_POINTS; step++) {
        named += crash_once(test, step);
    }
    CHECK(test, named > 0u);
}

CTEST_SUITE("procd_store_crash",
            {"no_event_names_a_missing_blob_at_any_crash_point", t_no_event_names_a_missing_blob_at_any_crash_point})
