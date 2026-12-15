#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/trade/recipes/catalog/recipes_catalog.h"
#include "systems/trade/recipes/catalog/recipes_lock.h"

static void t_recipes_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&recipes_catalog, &report), EVCAT_OK);
}

static void t_recipes_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&recipes_catalog, recipes_lock, recipes_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

CTEST_SUITE("recipes_lock",
            {"recipes_catalog_layout_holds", t_recipes_catalog_layout_holds},
            {"recipes_lock_matches_catalog", t_recipes_lock_matches_catalog})
