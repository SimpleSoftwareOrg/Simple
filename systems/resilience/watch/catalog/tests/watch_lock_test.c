#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/resilience/catalog/resilience_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/resilience/watch/catalog/resilience_watch_lock.h"
#include "systems/resilience/watch/catalog/watch_catalog.h"

static void t_watch_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&resilience_watch_catalog, &report), EVCAT_OK);
}

static void t_watch_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&resilience_watch_catalog, resilience_watch_lock, resilience_watch_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_watch_is_the_first_subsystem_of_resilience(ctest_t *test) {
    CHECK_EQ_STR(test, resilience_watch_catalog.name, "resilience.watch");
    CHECK_EQ_U64(test, resilience_watch_catalog.scope, 1);
    CHECK_EQ_U64(test, resilience_watch_catalog.library_count, 2);
    CHECK(test, resilience_watch_catalog.libraries[0] == &resilience_library);
    CHECK(test, resilience_watch_catalog.libraries[1] == &clock_library);
}

CTEST_SUITE("watch_lock",
            {"watch_catalog_layout_holds", t_watch_catalog_layout_holds},
            {"watch_lock_matches_catalog", t_watch_lock_matches_catalog},
            {"watch_is_the_first_subsystem_of_resilience", t_watch_is_the_first_subsystem_of_resilience})
