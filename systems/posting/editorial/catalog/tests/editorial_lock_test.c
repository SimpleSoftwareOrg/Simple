#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/catalog/editorial_lock.h"

static void t_editorial_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&editorial_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_editorial_lock_matches(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&editorial_catalog, editorial_lock, editorial_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_editorial_lock_is_stale_when_entry_removed(ctest_t *test) {
    evcat_lock_report report;
    ev_catalog shorter = editorial_catalog;
    shorter.entry_count = EDITORIAL_ENTRIES - 1;
    CHECK_EQ_I64(test, evcat_lock_check(&shorter, editorial_lock, editorial_lock_len, &report),
                 EVCAT_LOCK_ENTRY_REMOVED);
}

CTEST_SUITE("editorial_lock",
            {"editorial_layout_holds", t_editorial_layout_holds},
            {"editorial_lock_matches", t_editorial_lock_matches},
            {"editorial_lock_is_stale_when_entry_removed", t_editorial_lock_is_stale_when_entry_removed})
