#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/catalog/run_lock.h"

static void t_factory_run_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&factory_run_catalog, &report), EVCAT_OK);
}

static void t_factory_run_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&factory_run_catalog, factory_run_lock, factory_run_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_the_entries_keep_their_kinds(ctest_t *test) {
    const uint32_t base = RUN_SCOPE * EV_SCOPE_KINDS;
    CHECK_EQ_U64(test, factory_run_catalog.entry_count, 16u);
    CHECK(test, factory_run_catalog.entries[RUN_CONTAINER_WANTED - base] == &run_container_wanted_entry);
    CHECK(test, factory_run_catalog.entries[RUN_CONTAINER_STOP - base] == &run_container_stop_entry);
    CHECK(test, factory_run_catalog.entries[RUN_WANTED - base] == &run_wanted_entry);
    CHECK(test, factory_run_catalog.entries[RUN_LOST - base] == &run_lost_entry);
    CHECK(test, factory_run_catalog.entries[RUN_PROC_START_WANTED - base] == &proc_start_wanted_entry);
    CHECK(test, factory_run_catalog.entries[RUN_PROC_START_REFUSED - base] == &proc_start_refused_entry);
    CHECK(test, factory_run_catalog.entries[RUN_CLOCK_WAKE - base] == &clock_wake_entry);
    CHECK_EQ_U64(test, run_wanted_entry.tail_max_bytes, PROC_START_TAIL_MAX);
    CHECK_EQ_U64(test, 32u + RUN_WANTED_BYTES + run_wanted_entry.tail_max_bytes, 65520u);
}

CTEST_SUITE("factory_run_lock",
            {"factory_run_catalog_layout_holds", t_factory_run_catalog_layout_holds},
            {"factory_run_lock_matches_catalog", t_factory_run_lock_matches_catalog},
            {"the_entries_keep_their_kinds", t_the_entries_keep_their_kinds})
