#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/demo_shop/till/catalog/till_catalog.h"
#include "systems/demo_shop/till/catalog/till_lock.h"

static void t_the_lock_matches_the_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&till_catalog, till_lock, till_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

CTEST_SUITE("till_lock", {"the_lock_matches_the_catalog", t_the_lock_matches_the_catalog})
