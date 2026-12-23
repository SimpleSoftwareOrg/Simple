#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "apps/factory/scan_rows/scan_rows.h"

static const scan_rows_spec good = {.scan = "/srv/bin/factory-scan", .key_file = "/srv/key", .blobs = "/srv/data/blobs"};
static scan_rows rows;

static void t_the_row_scans_two_blobs_with_the_key_file(ctest_t *test) {
    CHECK(test, scan_rows_build(&good, &rows));
    CHECK_EQ_MEM(test, rows.row.name, strlen(rows.row.name), "factory-scan", 12u);
    CHECK_EQ_U64(test, rows.row.template_count, SCAN_ROWS_TEMPLATES);
    CHECK_EQ_MEM(test, rows.templates[0].prefix, strlen(rows.templates[0].prefix), "/srv/key", 8u);
    for (size_t index = 1; index < SCAN_ROWS_TEMPLATES; index++) {
        CHECK_EQ_U64(test, rows.templates[index].slot, PROCD_SLOT_IDENT);
        CHECK_EQ_MEM(test, rows.templates[index].prefix, strlen(rows.templates[index].prefix), "/srv/data/blobs/", 16u);
    }
}

static void t_the_publish_row_scans_three_blobs(ctest_t *test) {
    CHECK(test, scan_rows_build(&good, &rows));
    CHECK_EQ_MEM(test, rows.publish.name, strlen(rows.publish.name), "factory-scan-publish", 20u);
    CHECK_EQ_MEM(test, rows.publish.path, strlen(rows.publish.path), "/srv/bin/factory-scan", 21u);
    CHECK_EQ_U64(test, rows.publish.template_count, SCAN_ROWS_TEMPLATES + 1u);
    CHECK(test, rows.publish.templates == rows.templates);
    CHECK_EQ_U64(test, rows.templates[SCAN_ROWS_TEMPLATES].slot, PROCD_SLOT_IDENT);
    CHECK(test, rows.templates[SCAN_ROWS_TEMPLATES].prefix == rows.blob_prefix);
}

static void t_the_text_row_scans_one_blob_as_plain_text(ctest_t *test) {
    CHECK(test, scan_rows_build(&good, &rows));
    CHECK_EQ_STR(test, rows.text.name, "factory-scan-text");
    CHECK_EQ_STR(test, rows.text.path, "/srv/bin/factory-scan");
    CHECK_EQ_U64(test, rows.text.template_count, 3u);
    CHECK(test, rows.text.templates == rows.text_templates);
    CHECK_EQ_STR(test, rows.text_templates[0].prefix, "/srv/key");
    CHECK_EQ_U64(test, rows.text_templates[0].slot, PROCD_SLOT_NONE);
    CHECK_EQ_STR(test, rows.text_templates[1].prefix, "--plain");
    CHECK_EQ_U64(test, rows.text_templates[1].slot, PROCD_SLOT_NONE);
    CHECK_EQ_STR(test, rows.text_templates[2].prefix, "/srv/data/blobs/");
    CHECK_EQ_U64(test, rows.text_templates[2].slot, PROCD_SLOT_IDENT);
    CHECK(test, rows.row.templates == rows.templates && rows.publish.templates == rows.templates);
    CHECK(test, rows.templates[1].prefix == rows.blob_prefix && rows.templates[2].prefix == rows.blob_prefix);
}

static void t_a_path_that_is_not_absolute_is_refused(ctest_t *test) {
    scan_rows_spec spec = good;
    spec.key_file = "key";
    CHECK(test, !scan_rows_build(&spec, &rows));
    CHECK_EQ_U64(test, rows.row.template_count, 0u);
    spec = good;
    spec.blobs = NULL;
    CHECK(test, !scan_rows_build(&spec, &rows));
    spec = good;
    spec.key_file = "/srv/data/../key";
    CHECK(test, !scan_rows_build(&spec, &rows));
    CHECK(test, !scan_rows_build(NULL, &rows));
    CHECK(test, !scan_rows_build(&good, NULL));
}

CTEST_SUITE("scan_rows", {"the_row_scans_two_blobs_with_the_key_file", t_the_row_scans_two_blobs_with_the_key_file},
            {"the_publish_row_scans_three_blobs", t_the_publish_row_scans_three_blobs},
            {"the_text_row_scans_one_blob_as_plain_text", t_the_text_row_scans_one_blob_as_plain_text},
            {"a_path_that_is_not_absolute_is_refused", t_a_path_that_is_not_absolute_is_refused})
