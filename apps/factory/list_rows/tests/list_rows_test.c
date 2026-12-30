#include <string.h>

#include "apps/factory/list_rows/list_rows.h"
#include "ctest/ctest.h"
#include "systems/factory_work/run/run_issues/run_issues.h"

static list_rows rows;
static char long_path[BRIEF_ROWS_TEXT_BYTES + 1];

static list_rows_spec good_spec(void) {
    list_rows_spec spec = {.github = "/usr/bin/gh", .home = "/srv/factory/work/gh", .config = "/srv/settings/gh",
                            .label = list_rows_label, .repository = "someone/clock"};
    return spec;
}

static void t_the_row_lists_open_issues(ctest_t *test) {
    list_rows_spec spec = good_spec();
    CHECK(test, list_rows_build(&spec, &rows));
    CHECK_EQ_STR(test, rows.row.name, run_issues_program);
    CHECK_EQ_STR(test, rows.row.path, "/usr/bin/gh");
    CHECK_EQ_U64(test, rows.row.template_count, 14u);
    CHECK_EQ_STR(test, rows.row.templates[1].prefix, "list");
    CHECK_EQ_STR(test, rows.row.templates[3].prefix, "someone/clock");
    CHECK_EQ_STR(test, rows.row.templates[7].prefix, "factory");
    CHECK_EQ_STR(test, rows.row.templates[9].prefix, "40");
    CHECK_EQ_STR(test, rows.row.templates[13].prefix, ".[] | \"\\(.number)\\t\\(.title)\"");
    for (uint32_t index = 0; index < LIST_ROWS_TEMPLATES; index++) {
        CHECK_EQ_U64(test, rows.row.templates[index].slot, PROCD_SLOT_NONE);
    }
    CHECK_EQ_U64(test, rows.row.env_count, 7u);
    CHECK_EQ_STR(test, rows.row.environment[5], "HOME=/srv/factory/work/gh");
    CHECK_EQ_STR(test, rows.row.environment[6], "GH_CONFIG_DIR=/srv/settings/gh");
}

static void t_bad_specs_give_no_row(ctest_t *test) {
    static const char *const labels[] = {NULL, "", "-x", "two words", "a,b", "semi;colon"};
    list_rows_spec spec = good_spec();
    for (uint32_t index = 0; index < sizeof labels / sizeof labels[0]; index++) {
        spec.label = labels[index];
        CHECK(test, !list_rows_build(&spec, &rows));
    }
    spec = good_spec();
    spec.github = "gh";
    CHECK(test, !list_rows_build(&spec, &rows));
    spec = good_spec();
    memset(long_path, 'a', sizeof long_path - 1u);
    long_path[0] = '/';
    spec.home = long_path;
    CHECK(test, !list_rows_build(&spec, &rows));
    spec = good_spec();
    spec.config = NULL;
    CHECK(test, !list_rows_build(&spec, &rows));
    spec = good_spec();
    spec.repository = "clock";
    CHECK(test, !list_rows_build(&spec, &rows));
    CHECK(test, !list_rows_build(NULL, &rows));
    CHECK(test, !list_rows_build(&spec, NULL));
}

static void t_a_label_has_at_most_48_letters(ctest_t *test) {
    static char label[LIST_ROWS_LABEL_MAX + 2];
    list_rows_spec spec = good_spec();
    memset(label, 0, sizeof label);
    memset(label, 'a', LIST_ROWS_LABEL_MAX);
    spec.label = label;
    CHECK(test, list_rows_label_ok(label) && list_rows_build(&spec, &rows));
    CHECK_EQ_STR(test, rows.row.templates[LIST_ROWS_LABEL].prefix, label);
    label[LIST_ROWS_LABEL_MAX] = 'a';
    CHECK(test, !list_rows_label_ok(label) && !list_rows_build(&spec, &rows));
}

CTEST_SUITE("list_rows",
            {"a_label_has_at_most_48_letters", t_a_label_has_at_most_48_letters},
            {"the_row_lists_open_issues", t_the_row_lists_open_issues},
            {"bad_specs_give_no_row", t_bad_specs_give_no_row})
