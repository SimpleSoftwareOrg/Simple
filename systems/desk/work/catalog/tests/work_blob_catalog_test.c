#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/desk/work/catalog/work_catalog.h"

static void t_work_blob_entries_are_appended_after_the_existing_entries(ctest_t *test) {
    CHECK_EQ_U64(test, work_catalog.entry_count, 103);
    CHECK_EQ_U64(test, WORK_OUTCALL_REQUEST_BLOBS, 8271);
    CHECK_EQ_U64(test, WORK_OUTCALL_ANSWERED_BLOBS, 8272);
    CHECK_EQ_U64(test, WORK_OUTCALL_REQUEST_HEADERS, 8267);
    CHECK_EQ_U64(test, WORK_OUTCALL_ANSWERED_HEADERS, 8268);
    CHECK_EQ_STR(test, work_catalog.entries[79]->name, "outcall.request_blobs");
    CHECK_EQ_STR(test, work_catalog.entries[80]->name, "outcall.answered_blobs");
}

static void t_work_blob_entries_fit_the_catalog_layout(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_U64(test, work_catalog.entries[79]->fixed_bytes, 224);
    CHECK_EQ_U64(test, work_catalog.entries[80]->fixed_bytes, 104);
    CHECK_EQ_I64(test, work_catalog.entries[79]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[80]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, evcat_check(&work_catalog, &report), EVCAT_OK);
}

CTEST_SUITE("work_blob_catalog",
            {"work_blob_entries_are_appended_after_the_existing_entries",
             t_work_blob_entries_are_appended_after_the_existing_entries},
            {"work_blob_entries_fit_the_catalog_layout",
             t_work_blob_entries_fit_the_catalog_layout})
