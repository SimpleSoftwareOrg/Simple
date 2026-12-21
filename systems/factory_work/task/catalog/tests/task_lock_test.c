#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/factory_work/task/catalog/task_catalog.h"
#include "systems/factory_work/task/catalog/task_lock.h"

static void t_factory_task_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&factory_task_catalog, &report), EVCAT_OK);
}

static void t_factory_task_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&factory_task_catalog, factory_task_lock, factory_task_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

CTEST_SUITE("factory_task_lock",
            {"factory_task_catalog_layout_holds", t_factory_task_catalog_layout_holds},
            {"factory_task_lock_matches_catalog", t_factory_task_lock_matches_catalog})
