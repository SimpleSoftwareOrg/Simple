#include <string.h>

#include "apps/factory/issue_rows/issue_rows.h"
#include "ctest/ctest.h"
#include "systems/factory_work/run/run_issues/run_issues.h"

static issue_rows rows;
static char long_path[BRIEF_ROWS_TEXT_BYTES + 1];

static issue_rows_spec good_spec(void) {
    issue_rows_spec spec = {.github = "/usr/bin/gh", .home = "/srv/factory/work/gh", .config = "/srv/settings/gh",
                            .label = issue_rows_label};
    return spec;
}

static void t_the_row_lists_open_issues(ctest_t *test) {
    issue_rows_spec spec = good_spec();
    CHECK(test, issue_rows_build(&spec, &rows));
    CHECK_EQ_STR(test, rows.row.name, run_issues_program);
    CHECK_EQ_STR(test, rows.row.path, "/usr/bin/gh");
    CHECK_EQ_U64(test, rows.row.template_count, 14u);
    CHECK_EQ_STR(test, rows.row.templates[1].prefix, "list");
    CHECK_EQ_STR(test, rows.row.templates[3].prefix, "SimpleSoftwareOrg/jui");
    CHECK_EQ_STR(test, rows.row.templates[7].prefix, "factory");
    CHECK_EQ_STR(test, rows.row.templates[9].prefix, "40");
    CHECK_EQ_STR(test, rows.row.templates[13].prefix, ".[] | \"\\(.number)\\t\\(.title)\"");
    for (uint32_t index = 0; index < ISSUE_ROWS_TEMPLATES; index++) {
        CHECK_EQ_U64(test, rows.row.templates[index].slot, PROCD_SLOT_NONE);
    }
    CHECK_EQ_U64(test, rows.row.env_count, 7u);
    CHECK_EQ_STR(test, rows.row.environment[5], "HOME=/srv/factory/work/gh");
    CHECK_EQ_STR(test, rows.row.environment[6], "GH_CONFIG_DIR=/srv/settings/gh");
}

static void t_bad_specs_give_no_row(ctest_t *test) {
    static const char *const labels[] = {NULL, "", "-x", "two words", "a,b", "semi;colon"};
    issue_rows_spec spec = good_spec();
    for (uint32_t index = 0; index < sizeof labels / sizeof labels[0]; index++) {
        spec.label = labels[index];
        CHECK(test, !issue_rows_build(&spec, &rows));
    }
    spec = good_spec();
    spec.github = "gh";
    CHECK(test, !issue_rows_build(&spec, &rows));
    spec = good_spec();
    memset(long_path, 'a', sizeof long_path - 1u);
    long_path[0] = '/';
    spec.home = long_path;
    CHECK(test, !issue_rows_build(&spec, &rows));
    spec = good_spec();
    spec.config = NULL;
    CHECK(test, !issue_rows_build(&spec, &rows));
    CHECK(test, !issue_rows_build(NULL, &rows));
    CHECK(test, !issue_rows_build(&spec, NULL));
}

CTEST_SUITE("issue_rows",
            {"the_row_lists_open_issues", t_the_row_lists_open_issues},
            {"bad_specs_give_no_row", t_bad_specs_give_no_row})
