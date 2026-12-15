#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/house/cases/catalog/cases_catalog.h"
#include "systems/house/cases/catalog/cases_lock.h"

static void t_cases_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&cases_catalog, &report), EVCAT_OK);
}

static void t_cases_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&cases_catalog, cases_lock, cases_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

CTEST_SUITE("cases_lock",
            {"cases_catalog_layout_holds", t_cases_catalog_layout_holds},
            {"cases_lock_matches_catalog", t_cases_lock_matches_catalog})
