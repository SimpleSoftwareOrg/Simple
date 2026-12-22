#include "ctest/ctest.h"
#include "lib/mod/page/catalog/page_catalog.h"
#include "lib/mod/page/catalog/page_lock.h"
#include "lib/rt/evcat/evcat.h"

static void t_the_catalog_holds_its_layout(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&page_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_the_lock_matches_the_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&page_library, page_lock, page_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

CTEST_SUITE("page_lock",
            {"the_catalog_holds_its_layout", t_the_catalog_holds_its_layout},
            {"the_lock_matches_the_catalog", t_the_lock_matches_the_catalog})
