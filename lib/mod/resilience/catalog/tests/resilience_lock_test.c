#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/mod/resilience/catalog/resilience_catalog.h"
#include "lib/mod/resilience/catalog/resilience_lock.h"
#include "lib/rt/evcat/evcat.h"

static void t_resilience_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&resilience_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_resilience_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&resilience_library, resilience_lock, resilience_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_resilience_is_a_library_of_19_entries(ctest_t *test) {
    core_str_t lock = {(const char *)resilience_lock, resilience_lock_len};
    CHECK_EQ_STR(test, resilience_library.name, "resilience");
    CHECK_EQ_U64(test, resilience_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, resilience_library.entry_count, 19);
    CHECK_EQ_U64(test, resilience_library.library_count, 0);
    CHECK(test, core_str_starts_with(lock, core_str_from_cstr("lock 1 resilience library\n")));
    CHECK(test, core_str_find(lock, core_str_from_cstr("\nhead 19 ")) != CORE_NPOS);
}

CTEST_SUITE("resilience_lock",
            {"resilience_catalog_layout_holds", t_resilience_catalog_layout_holds},
            {"resilience_lock_matches_catalog", t_resilience_lock_matches_catalog},
            {"resilience_is_a_library_of_19_entries", t_resilience_is_a_library_of_19_entries})
