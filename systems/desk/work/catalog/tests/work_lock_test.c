#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/desk/work/catalog/work_catalog.h"
#include "systems/desk/work/catalog/work_lock.h"

static void t_work_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&work_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_work_lock_matches(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&work_catalog, work_lock, work_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_work_lock_rejects_missing_entry(ctest_t *test) {
    evcat_lock_report report;
    ev_catalog shorter = work_catalog;
    shorter.entry_count = 11;
    CHECK_EQ_I64(test, evcat_lock_check(&shorter, work_lock, work_lock_len, &report), EVCAT_LOCK_ENTRY_REMOVED);
}

CTEST_SUITE("work_lock",
            {"work_layout_holds", t_work_layout_holds},
            {"work_lock_matches", t_work_lock_matches},
            {"work_lock_rejects_missing_entry", t_work_lock_rejects_missing_entry})
