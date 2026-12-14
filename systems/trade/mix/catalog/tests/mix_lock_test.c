#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/trade/mix/catalog/mix_catalog.h"
#include "systems/trade/mix/catalog/mix_lock.h"

static void t_mix_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&mix_catalog, &report), EVCAT_OK);
}

static void t_mix_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&mix_catalog, mix_lock, mix_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

CTEST_SUITE("mix_lock",
            {"mix_catalog_layout_holds", t_mix_catalog_layout_holds},
            {"mix_lock_matches_catalog", t_mix_lock_matches_catalog})
