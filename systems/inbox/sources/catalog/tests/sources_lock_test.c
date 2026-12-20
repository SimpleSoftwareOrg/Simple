#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"
#include "systems/inbox/sources/catalog/sources_lock.h"

static void t_sources_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&sources_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_sources_lock_matches(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&sources_catalog, sources_lock, sources_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_sources_lock_is_stale_when_entry_removed(ctest_t *test) {
    evcat_lock_report report;
    ev_catalog shorter = sources_catalog;
    shorter.entry_count = 28;
    CHECK_EQ_I64(test, evcat_lock_check(&shorter, sources_lock, sources_lock_len, &report),
                 EVCAT_LOCK_ENTRY_REMOVED);
}

CTEST_SUITE("sources_lock",
            {"sources_layout_holds", t_sources_layout_holds},
            {"sources_lock_matches", t_sources_lock_matches},
            {"sources_lock_is_stale_when_entry_removed", t_sources_lock_is_stale_when_entry_removed})
