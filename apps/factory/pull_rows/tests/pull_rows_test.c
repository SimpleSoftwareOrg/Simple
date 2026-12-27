#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/pull_rows/pull_rows.h"
#include "ctest/ctest.h"

static const pull_rows_spec good_spec = {.program = "/usr/bin/gh", .home = "/srv/factory/home",
                                         .config = "/srv/factory/gh-config", .repository = "someone/clock"};
static pull_rows rows;

static bool template_is(const procd_template *item, const char *prefix, uint8_t slot) {
    if (item->suffix != NULL || item->slot != slot) return false;
    if (prefix == NULL) return item->prefix == NULL;
    return item->prefix != NULL && strcmp(item->prefix, prefix) == 0;
}

static void t_the_row_names_the_gh_pull_program(ctest_t *test) {
    CHECK(test, pull_rows_build(&good_spec, &rows));
    CHECK_EQ_STR(test, rows.row.name, "gh-pull");
    CHECK_EQ_STR(test, rows.row.path, "/usr/bin/gh");
    CHECK_EQ_U64(test, rows.row.template_count, PULL_ROWS_TEMPLATES);
    CHECK(test, rows.row.templates != NULL);
    CHECK(test, rows.row.environment == rows.environment);
    CHECK_EQ_U64(test, rows.row.env_count, PULL_ROWS_ENV);
    CHECK(test, !rows.row.untrusted);
    CHECK_EQ_U64(test, rows.row.nproc_limit, 0u);
}

static void t_the_command_words_are_the_first_eight_arguments(ctest_t *test) {
    const procd_template *templates;
    CHECK(test, pull_rows_build(&good_spec, &rows));
    templates = rows.row.templates;
    CHECK(test, template_is(&templates[0], "pr", PROCD_SLOT_NONE));
    CHECK(test, template_is(&templates[1], "view", PROCD_SLOT_NONE));
    CHECK(test, template_is(&templates[2], NULL, PROCD_SLOT_UINT));
    CHECK(test, template_is(&templates[3], "--repo", PROCD_SLOT_NONE));
    CHECK(test, template_is(&templates[4], "someone/clock", PROCD_SLOT_NONE));
    CHECK(test, template_is(&templates[5], "--json", PROCD_SLOT_NONE));
    CHECK(test, template_is(&templates[6], "state,statusCheckRollup,mergeable", PROCD_SLOT_NONE));
    CHECK(test, template_is(&templates[7], "--jq", PROCD_SLOT_NONE));
}

static void t_the_ninth_argument_is_the_expression(ctest_t *test) {
    CHECK(test, pull_rows_build(&good_spec, &rows));
    CHECK_EQ_U64(test, rows.row.templates[2].source, PROCD_FROM_REQUEST);
    CHECK(test, template_is(&rows.row.templates[8], pull_rows_expression, PROCD_SLOT_NONE));
}

static void t_the_seven_environment_entries_are_listed(ctest_t *test) {
    CHECK(test, pull_rows_build(&good_spec, &rows));
    CHECK_EQ_STR(test, rows.environment[0], "LC_ALL=C");
    CHECK_EQ_STR(test, rows.environment[1], "PATH=/usr/bin:/bin");
    CHECK_EQ_STR(test, rows.environment[2], "GH_PROMPT_DISABLED=1");
    CHECK_EQ_STR(test, rows.environment[3], "GH_NO_UPDATE_NOTIFIER=1");
    CHECK_EQ_STR(test, rows.environment[4], "NO_COLOR=1");
    CHECK_EQ_STR(test, rows.environment[5], "HOME=/srv/factory/home");
    CHECK_EQ_STR(test, rows.environment[6], "GH_CONFIG_DIR=/srv/factory/gh-config");
    CHECK(test, rows.row.environment[5] == rows.home);
    CHECK(test, rows.row.environment[6] == rows.config);
}

static void t_the_expression_is_one_whole_string(ctest_t *test) {
    static const char expected[] =
        "[.state] + ([.statusCheckRollup[]? | if .status then (if .status == \"COMPLETED\" then .conclusion else "
        "\"PENDING\" end) else .state end] | [length, (map(select(. == \"SUCCESS\" or . == \"SKIPPED\" or "
        ". == \"NEUTRAL\")) | length), (map(select(. == \"PENDING\" or . == \"EXPECTED\")) | length)]) + "
        "[.mergeable] | map(tostring) | join(\" \")";
    CHECK(test, strchr(expected, '\n') == NULL);
    CHECK_EQ_STR(test, pull_rows_expression, expected);
}

static bool all_zero(const pull_rows *value) {
    static const pull_rows zero;
    return memcmp(value, &zero, sizeof zero) == 0;
}

static void t_a_relative_or_bad_path_is_refused(ctest_t *test) {
    pull_rows_spec bad = good_spec;
    memset(&rows, 0x5a, sizeof rows);
    bad.program = "usr/bin/gh";
    CHECK(test, !pull_rows_build(&bad, &rows));
    CHECK(test, all_zero(&rows));
    bad = good_spec;
    bad.home = "/srv/factory/../home";
    memset(&rows, 0x5a, sizeof rows);
    CHECK(test, !pull_rows_build(&bad, &rows));
    CHECK(test, all_zero(&rows));
    bad = good_spec;
    bad.config = "/srv/factory/gh config";
    memset(&rows, 0x5a, sizeof rows);
    CHECK(test, !pull_rows_build(&bad, &rows));
    CHECK(test, all_zero(&rows));
    memset(&rows, 0x5a, sizeof rows);
    CHECK(test, !pull_rows_build(NULL, &rows));
    CHECK(test, all_zero(&rows));
    CHECK(test, !pull_rows_build(&good_spec, NULL));
}

static void t_a_repository_that_is_not_plain_is_refused(ctest_t *test) {
    pull_rows_spec bad = good_spec;
    bad.repository = "someone/clock --web";
    memset(&rows, 0x5a, sizeof rows);
    CHECK(test, !pull_rows_build(&bad, &rows));
    CHECK(test, all_zero(&rows));
}

CTEST_SUITE("pull_rows",
            {"a_repository_that_is_not_plain_is_refused", t_a_repository_that_is_not_plain_is_refused},
            {"the_row_names_the_gh_pull_program", t_the_row_names_the_gh_pull_program},
            {"the_command_words_are_the_first_eight_arguments", t_the_command_words_are_the_first_eight_arguments},
            {"the_ninth_argument_is_the_expression", t_the_ninth_argument_is_the_expression},
            {"the_seven_environment_entries_are_listed", t_the_seven_environment_entries_are_listed},
            {"the_expression_is_one_whole_string", t_the_expression_is_one_whole_string},
            {"a_relative_or_bad_path_is_refused", t_a_relative_or_bad_path_is_refused})
