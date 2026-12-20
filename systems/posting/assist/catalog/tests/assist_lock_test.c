#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/assist/catalog/assist_lock.h"

static void t_assist_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&assist_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_assist_lock_matches(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&assist_catalog, assist_lock, assist_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_assist_lock_is_stale_when_entry_removed(ctest_t *test) {
    evcat_lock_report report;
    ev_catalog shorter = assist_catalog;
    shorter.entry_count = ASSIST_ENTRIES - 1;
    CHECK_EQ_I64(test, evcat_lock_check(&shorter, assist_lock, assist_lock_len, &report),
                 EVCAT_LOCK_ENTRY_REMOVED);
}

CTEST_SUITE("assist_lock",
            {"assist_layout_holds", t_assist_layout_holds},
            {"assist_lock_matches", t_assist_lock_matches},
            {"assist_lock_is_stale_when_entry_removed", t_assist_lock_is_stale_when_entry_removed})
