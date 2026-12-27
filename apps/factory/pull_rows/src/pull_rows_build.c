#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/clone_rows/clone_rows.h"
#include "apps/factory/pull_rows/pull_rows.h"

const char pull_rows_expression[] =
    "[.state] + ([.statusCheckRollup[]? | if .status then (if .status == \"COMPLETED\" then .conclusion else "
    "\"PENDING\" end) else .state end] | [length, (map(select(. == \"SUCCESS\" or . == \"SKIPPED\" or "
    ". == \"NEUTRAL\")) | length), (map(select(. == \"PENDING\" or . == \"EXPECTED\")) | length)]) + "
    "[.mergeable] | map(tostring) | join(\" \")";

static const procd_template pull_rows_templates[PULL_ROWS_TEMPLATES] = {
    {.prefix = "pr"},
    {.prefix = "view"},
    {.slot = PROCD_SLOT_UINT, .source = PROCD_FROM_REQUEST},
    {.prefix = "--repo"},
    {.prefix = NULL},
    {.prefix = "--json"},
    {.prefix = "state,statusCheckRollup,mergeable"},
    {.prefix = "--jq"},
    {.prefix = pull_rows_expression},
};

static bool text_join(char *into, const char *prefix, const char *value) {
    size_t prefix_len = strlen(prefix);
    size_t value_len = strlen(value);
    if (prefix_len + value_len + 1u > PULL_ROWS_TEXT_BYTES) return false;
    memcpy(into, prefix, prefix_len);
    memcpy(into + prefix_len, value, value_len);
    into[prefix_len + value_len] = '\0';
    return true;
}

static void fill_environment(pull_rows *rows) {
    rows->environment[0] = "LC_ALL=C";
    rows->environment[1] = "PATH=/usr/bin:/bin";
    rows->environment[2] = "GH_PROMPT_DISABLED=1";
    rows->environment[3] = "GH_NO_UPDATE_NOTIFIER=1";
    rows->environment[4] = "NO_COLOR=1";
    rows->environment[5] = rows->home;
    rows->environment[6] = rows->config;
}

static void fill_rows(const pull_rows_spec *spec, pull_rows *rows) {
    fill_environment(rows);
    memcpy(rows->templates, pull_rows_templates, sizeof rows->templates);
    rows->templates[PULL_ROWS_REPOSITORY].prefix = spec->repository;
    rows->row = (procd_program){.name = "gh-pull", .path = spec->program, .templates = rows->templates,
                               .environment = rows->environment, .template_count = PULL_ROWS_TEMPLATES,
                               .env_count = PULL_ROWS_ENV};
}

bool pull_rows_build(const pull_rows_spec *spec, pull_rows *rows) {
    if (rows == NULL) return false;
    memset(rows, 0, sizeof *rows);
    if (spec == NULL) return false;
    if (!clone_rows_path_ok(spec->program) || !clone_rows_path_ok(spec->home)) return false;
    if (!clone_rows_path_ok(spec->config) || !clone_rows_repository_ok(spec->repository)) return false;
    if (!text_join(rows->home, "HOME=", spec->home)) {
        memset(rows, 0, sizeof *rows);
        return false;
    }
    if (!text_join(rows->config, "GH_CONFIG_DIR=", spec->config)) {
        memset(rows, 0, sizeof *rows);
        return false;
    }
    fill_rows(spec, rows);
    return true;
}
