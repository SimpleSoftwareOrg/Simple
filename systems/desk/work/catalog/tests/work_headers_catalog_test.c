#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/desk/work/catalog/work_catalog.h"

static void t_work_headers_are_appended_after_the_existing_entries(ctest_t *test) {
    CHECK_EQ_U64(test, work_catalog.entry_count, 103);
    CHECK_EQ_U64(test, WORK_OUTCALL_REQUEST_HEADERS, 8267);
    CHECK_EQ_U64(test, WORK_OUTCALL_ANSWERED_HEADERS, 8268);
    CHECK_EQ_U64(test, WORK_OUTCALL_REQUEST, 8242);
    CHECK_EQ_U64(test, WORK_OUTCALL_ANSWERED, 8243);
    CHECK_EQ_STR(test, work_catalog.entries[75]->name, "outcall.request_headers");
    CHECK_EQ_STR(test, work_catalog.entries[76]->name, "outcall.answered_headers");
    CHECK_EQ_STR(test, work_catalog.entries[77]->name, "work.guest_landmark_wanted");
    CHECK_EQ_STR(test, work_catalog.entries[78]->name, "work.guest_landmark_checked");
}

static void t_work_headers_entries_fit_the_catalog_layout(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_U64(test, work_catalog.entries[75]->fixed_bytes, 80);
    CHECK_EQ_U64(test, work_catalog.entries[76]->fixed_bytes, 104);
    CHECK_EQ_I64(test, work_catalog.entries[75]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[76]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, evcat_check(&work_catalog, &report), EVCAT_OK);
}

CTEST_SUITE("work_headers_catalog",
            {"work_headers_are_appended_after_the_existing_entries",
             t_work_headers_are_appended_after_the_existing_entries},
            {"work_headers_entries_fit_the_catalog_layout", t_work_headers_entries_fit_the_catalog_layout})
