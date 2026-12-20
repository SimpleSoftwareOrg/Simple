#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/guest/catalog/guest_lock.h"

static void t_guest_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&guest_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_guest_lock_matches(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&guest_catalog, guest_lock, guest_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_guest_lock_rejects_missing_entry(ctest_t *test) {
    evcat_lock_report report;
    ev_catalog shorter = guest_catalog;
    shorter.entry_count = 20;
    CHECK_EQ_I64(test, evcat_lock_check(&shorter, guest_lock, guest_lock_len, &report), EVCAT_LOCK_ENTRY_REMOVED);
}

CTEST_SUITE("guest_lock",
            {"guest_layout_holds", t_guest_layout_holds},
            {"guest_lock_matches", t_guest_lock_matches},
            {"guest_lock_rejects_missing_entry", t_guest_lock_rejects_missing_entry})
