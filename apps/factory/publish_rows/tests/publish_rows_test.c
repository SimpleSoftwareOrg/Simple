#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/clone_rows/clone_rows.h"
#include "apps/factory/image/image_factory_harvest.h"
#include "apps/factory/publish_rows/publish_rows.h"
#include "apps/factory/scan_rows/scan_rows.h"
#include "ctest/ctest.h"
#include "systems/factory_work/run/publish/publish.h"

enum { LINE_ROOM = 512, HARVEST_ROOM = 2048 };

static const char push_line[] = "-c credential.helper= -c credential.helper=!/usr/bin/gh auth git-credential push --quiet "
                                "https://github.com/someone/clock.git HEAD:refs/heads/agent/{} ";
static const char *const want_lines[PUBLISH_ROWS_COUNT] = {
    "ls-remote --heads https://github.com/someone/clock.git refs/heads/agent/{} ",
    "apply --index --whitespace=nowarn /srv/factory/blobs/{} ",
    "-c user.name=agent -c user.email=agent@local commit --quiet --no-verify --cleanup=verbatim -F /srv/factory/blobs/{} ",
    push_line,
    "api --method GET repos/someone/clock/pulls -f state=all -f head=someone:agent/{} --jq .[0].number // 0 ",
    "api --method POST repos/someone/clock/pulls --input /srv/factory/blobs/{} --jq .number ",
    "--no-replace-objects --attr-source=4b825dc642cb6eb9a060e54bf8d69288fbee4904 diff-tree -r -p --no-ext-diff --no-textconv --binary "
    "--no-renames --no-color --full-index --unified=3 --inter-hunk-context=0 --diff-algorithm=myers --indent-heuristic "
    "--src-prefix=a/ --dst-prefix=b/ --ignore-submodules=none {} {} -- ",
    "fetch --quiet --no-tags --no-recurse-submodules --no-auto-maintenance https://github.com/someone/clock.git "
    "refs/heads/agent/{} ",
    "--no-replace-objects rev-parse FETCH_HEAD FETCH_HEAD^@ "};
static const char *const diff_env[PUBLISH_ROWS_DIFF_ENV] = {
    "LC_ALL=C", "PATH=/usr/bin:/bin", "GIT_CONFIG_NOSYSTEM=1", "GIT_CONFIG_GLOBAL=/dev/null", "GIT_TERMINAL_PROMPT=0",
    "GIT_ATTR_NOSYSTEM=1"};
static const char *const push_env[PUBLISH_ROWS_PUSH_ENV] = {
    "LC_ALL=C", "PATH=/usr/bin:/bin", "GIT_CONFIG_NOSYSTEM=1", "GIT_CONFIG_GLOBAL=/dev/null", "GIT_TERMINAL_PROMPT=0",
    "HOME=/srv/factory/work/gh", "GH_CONFIG_DIR=/srv/hub-setting", "GH_PROMPT_DISABLED=1"};
static const char *const hub_env[PUBLISH_ROWS_GH_ENV] = {
    "LC_ALL=C", "PATH=/usr/bin:/bin", "GH_PROMPT_DISABLED=1", "GH_NO_UPDATE_NOTIFIER=1", "NO_COLOR=1",
    "HOME=/srv/factory/work/gh", "GH_CONFIG_DIR=/srv/hub-setting"};

static publish_rows rows;

static publish_rows_spec spec_of(void) {
    publish_rows_spec spec = {.git = "/usr/bin/git", .hub = "/usr/bin/gh", .blobs = "/srv/factory/blobs",
                              .home = "/srv/factory/work/gh", .config = "/srv/hub-setting", .repository = "someone/clock"};
    return spec;
}

static void append(char *line, const char *text) {
    size_t used = strlen(line);
    size_t len = strlen(text);
    if (used + len < LINE_ROOM) memcpy(line + used, text, len + 1u);
}

static void line_of(const procd_program *row, char *line) {
    line[0] = '\0';
    for (uint32_t index = 0; index < row->template_count; index++) {
        append(line, row->templates[index].prefix);
        if (row->templates[index].slot != PROCD_SLOT_NONE) append(line, "{}");
        append(line, row->templates[index].suffix);
        append(line, " ");
    }
}

static void check_env(ctest_t *test, const procd_program *row, const char *const *want, uint32_t count) {
    CHECK_EQ_U64(test, row->env_count, count);
    for (uint32_t index = 0; index < count && index < row->env_count; index++) CHECK_EQ_STR(test, row->environment[index], want[index]);
}

static void t_every_row_is_pinned(ctest_t *test) {
    publish_rows_spec spec = spec_of();
    static char line[LINE_ROOM];
    CHECK(test, publish_rows_build(&spec, &rows));
    for (uint32_t row = 0; row < PUBLISH_ROWS_COUNT; row++) {
        line_of(&rows.rows[row], line);
        CHECK_EQ_STR(test, line, want_lines[row]);
        CHECK_EQ_STR(test, rows.rows[row].name, publish_rows_programs[row]);
        CHECK_EQ_STR(test, rows.rows[row].path, row == PUBLISH_ROWS_FIND || row == PUBLISH_ROWS_MAKE ? "/usr/bin/gh" : "/usr/bin/git");
        CHECK(test, rows.rows[row].template_count <= PUBLISH_ROWS_TEMPLATES);
    }
}

static void t_only_three_rows_know_the_setting(ctest_t *test) {
    publish_rows_spec spec = spec_of();
    CHECK(test, publish_rows_build(&spec, &rows));
    for (uint32_t row = PUBLISH_ROWS_REF; row <= PUBLISH_ROWS_COMMIT; row++) {
        check_env(test, &rows.rows[row], clone_rows_environment, CLONE_ROWS_ENV_COUNT);
    }
    check_env(test, &rows.rows[PUBLISH_ROWS_DIFF], diff_env, PUBLISH_ROWS_DIFF_ENV);
    check_env(test, &rows.rows[PUBLISH_ROWS_FETCH], clone_rows_environment, CLONE_ROWS_ENV_COUNT);
    check_env(test, &rows.rows[PUBLISH_ROWS_FETCHED], clone_rows_environment, CLONE_ROWS_ENV_COUNT);
    check_env(test, &rows.rows[PUBLISH_ROWS_PUSH], push_env, PUBLISH_ROWS_PUSH_ENV);
    check_env(test, &rows.rows[PUBLISH_ROWS_FIND], hub_env, PUBLISH_ROWS_GH_ENV);
    check_env(test, &rows.rows[PUBLISH_ROWS_MAKE], hub_env, PUBLISH_ROWS_GH_ENV);
    for (uint32_t row = 0; row < PUBLISH_ROWS_COUNT; row++) {
        static char line[LINE_ROOM];
        line_of(&rows.rows[row], line);
        CHECK(test, strstr(line, "hub-setting") == NULL);
    }
}

static void t_the_names_are_those_of_the_module(ctest_t *test) {
    static const uint8_t steps[PUBLISH_ROWS_COUNT] = {PUBLISH_STEP_REF, PUBLISH_STEP_APPLY, PUBLISH_STEP_COMMIT,
                                                      PUBLISH_STEP_PUSH, PUBLISH_STEP_FIND, PUBLISH_STEP_MAKE,
                                                      PUBLISH_STEP_DIFF, PUBLISH_STEP_FETCH, PUBLISH_STEP_FETCHED};
    for (uint32_t row = 0; row < PUBLISH_ROWS_COUNT; row++) {
        CHECK_EQ_STR(test, publish_rows_programs[row], publish_programs[steps[row]]);
    }
    CHECK_EQ_STR(test, publish_programs[PUBLISH_STEP_THERE], publish_programs[PUBLISH_STEP_DIFF]);
    CHECK_EQ_STR(test, publish_programs[PUBLISH_STEP_COPY], clone_rows_programs[CLONE_ROWS_COPY]);
    CHECK_EQ_STR(test, publish_programs[PUBLISH_STEP_SWITCH], clone_rows_programs[CLONE_ROWS_SWITCH]);
    CHECK_EQ_STR(test, publish_programs[PUBLISH_STEP_SCAN], scan_rows_publish_program);
}

static const char *harvest_part(void) {
    static const char start[] = "print_patch() {";
    static char part[HARVEST_ROOM];
    const char *script = (const char *)factory_image_factory_harvest_bytes;
    const char *from = strstr(script, start);
    const char *end = from == NULL ? NULL : strstr(from, "\n}\n");
    if (end == NULL || (size_t)(end - from) >= sizeof part) return "";
    memcpy(part, from, (size_t)(end - from));
    part[end - from] = '\0';
    return part;
}

static uint32_t options_of(const char *text) {
    uint32_t found = 0;
    for (const char *place = strstr(text, " --"); place != NULL; place = strstr(place + 1, " --")) found++;
    return found;
}

static void t_the_harvest_prints_with_the_same_options(ctest_t *test) {
    publish_rows_spec spec = spec_of();
    const procd_program *row = &rows.rows[PUBLISH_ROWS_DIFF];
    const char *part = harvest_part();
    uint32_t options = 0;
    CHECK(test, publish_rows_build(&spec, &rows));
    for (uint32_t index = 0; index < row->template_count; index++) {
        const char *word = row->templates[index].prefix;
        if (strncmp(word, "--attr-source=", 14u) == 0) word = "--attr-source=\"$no_attributes\"";
        if (strncmp(word, "--", 2u) == 0) CHECK(test, strstr(part, word) != NULL);
        if (strncmp(word, "--", 2u) == 0) options++;
    }
    CHECK_EQ_U64(test, options, 16u);
    CHECK_EQ_U64(test, options_of(part), options + 1u);
    CHECK(test, strstr(part, " diff --cached ") != NULL);
    CHECK(test, strstr((const char *)factory_image_factory_harvest_bytes,
                       "\nno_attributes=4b825dc642cb6eb9a060e54bf8d69288fbee4904\n") != NULL);
}

static void t_bad_paths_are_refused(ctest_t *test) {
    for (uint32_t field = 0; field < 7u; field++) {
        publish_rows_spec spec = spec_of();
        const char **paths[] = {&spec.git, &spec.hub, &spec.blobs, &spec.home, &spec.config, &spec.bare, &spec.repository};
        *paths[field] = "srv/../factory;x";
        CHECK(test, !publish_rows_build(&spec, &rows));
        CHECK(test, rows.rows[0].name == NULL);
    }
    CHECK(test, !publish_rows_build(NULL, &rows));
}

static void t_a_bare_repository_takes_the_address(ctest_t *test) {
    publish_rows_spec spec = spec_of();
    static char line[LINE_ROOM];
    spec.bare = "/srv/factory/bare.git";
    CHECK(test, publish_rows_build(&spec, &rows));
    line_of(&rows.rows[PUBLISH_ROWS_PUSH], line);
    CHECK(test, strstr(line, " /srv/factory/bare.git HEAD:refs/heads/agent/{} ") != NULL);
    CHECK(test, strstr(line, "github.com") == NULL);
}

static void t_the_longest_repository_fits(ctest_t *test) {
    static char repository[CLONE_ROWS_REPOSITORY_MAX + 2];
    publish_rows_spec spec = spec_of();
    memset(repository, 'a', sizeof repository - 1u);
    repository[1] = '/';
    spec.repository = repository;
    CHECK(test, !publish_rows_build(&spec, &rows));
    repository[CLONE_ROWS_REPOSITORY_MAX] = '\0';
    CHECK(test, publish_rows_build(&spec, &rows));
    CHECK_EQ_STR(test, rows.branch, "head=a:agent/");
}

CTEST_SUITE("publish_rows",
            {"the_longest_repository_fits", t_the_longest_repository_fits},
            {"every_row_is_pinned", t_every_row_is_pinned},
            {"only_three_rows_know_the_setting", t_only_three_rows_know_the_setting},
            {"the_names_are_those_of_the_module", t_the_names_are_those_of_the_module},
            {"the_harvest_prints_with_the_same_options", t_the_harvest_prints_with_the_same_options},
            {"bad_paths_are_refused", t_bad_paths_are_refused},
            {"a_bare_repository_takes_the_address", t_a_bare_repository_takes_the_address})
