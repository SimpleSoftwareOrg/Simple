#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "apps/factory/said_rows/said_rows.h"

static const said_rows_spec good = {.said = "/srv/bin/factory-said", .key_file = "/srv/key", .blobs = "/srv/data/blobs"};
static said_rows rows;

static void t_the_row_names_paths_and_one_blob(ctest_t *test) {
    CHECK(test, said_rows_build(&good, &rows));
    CHECK_EQ_STR(test, rows.row.name, "factory-said");
    CHECK_EQ_U64(test, rows.row.template_count, SAID_ROWS_TEMPLATES);
    CHECK_EQ_STR(test, rows.templates[0].prefix, "/srv/key");
    CHECK_EQ_STR(test, rows.templates[1].prefix, "/srv/data/blobs");
    CHECK_EQ_STR(test, rows.templates[2].prefix, "/srv/data/blobs/");
    CHECK(test, rows.templates[0].slot == PROCD_SLOT_NONE && rows.templates[1].slot == PROCD_SLOT_NONE);
    CHECK_EQ_U64(test, rows.templates[2].slot, PROCD_SLOT_IDENT);
}

static void t_a_path_that_is_not_absolute_is_refused(ctest_t *test) {
    said_rows_spec spec = good;
    spec.key_file = "key";
    CHECK(test, !said_rows_build(&spec, &rows));
    CHECK_EQ_U64(test, rows.row.template_count, 0u);
    spec = good;
    spec.blobs = NULL;
    CHECK(test, !said_rows_build(&spec, &rows));
    spec = good;
    spec.said = "/srv/../factory-said";
    CHECK(test, !said_rows_build(&spec, &rows));
    CHECK(test, !said_rows_build(NULL, &rows) && !said_rows_build(&good, NULL));
}

static void t_the_program_is_the_one_beside_the_scan(ctest_t *test) {
    char path[32];
    CHECK(test, said_rows_beside("/srv/bin/factory-scan", path, sizeof path));
    CHECK_EQ_STR(test, path, "/srv/bin/factory-said");
    CHECK(test, said_rows_beside("/scan", path, sizeof path));
    CHECK_EQ_STR(test, path, "/factory-said");
    CHECK(test, !said_rows_beside("scan", path, sizeof path) && !said_rows_beside(NULL, path, sizeof path));
    CHECK(test, !said_rows_beside("/srv/a/long/way/to/bin/factory-scan", path, sizeof path));
}

CTEST_SUITE("said_rows", {"the_row_names_paths_and_one_blob", t_the_row_names_paths_and_one_blob},
            {"a_path_that_is_not_absolute_is_refused", t_a_path_that_is_not_absolute_is_refused},
            {"the_program_is_the_one_beside_the_scan", t_the_program_is_the_one_beside_the_scan})
