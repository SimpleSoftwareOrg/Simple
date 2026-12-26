#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/factory_work/projects/catalog/projects_kinds.h"
#include "systems/factory_work/projects/catalog/projects_lock.h"

static void t_the_catalog_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&factory_projects_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, PROJECTS_HELD - PROJECTS_SET, 1);
}

static void t_the_lock_matches(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&factory_projects_catalog, factory_projects_lock, factory_projects_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

CTEST_SUITE("factory_projects_lock", {"the_catalog_holds", t_the_catalog_holds}, {"the_lock_matches", t_the_lock_matches})
