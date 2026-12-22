#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/clone_rows/clone_rows.h"
#include "apps/factory/issue_rows/issue_rows.h"

const char issue_rows_name[] = "gh-issues";
const char issue_rows_label[] = "factory";

static const char issue_rows_home[] = "HOME=";
static const char issue_rows_config[] = "GH_CONFIG_DIR=";
static const char issue_rows_letters[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-";

static const procd_template issue_rows_list[ISSUE_ROWS_TEMPLATES] = {
    {.prefix = "issue"}, {.prefix = "list"}, {.prefix = "--repo"}, {.prefix = "SimpleSoftwareOrg/jui"},
    {.prefix = "--state"}, {.prefix = "open"}, {.prefix = "--label"}, {.prefix = issue_rows_label},
    {.prefix = "--limit"}, {.prefix = "40"}, {.prefix = "--json"}, {.prefix = "number,title"},
    {.prefix = "--jq"}, {.prefix = ".[] | \"\\(.number)\\t\\(.title)\""}};

static bool label_ok(const char *label) {
    size_t len = label == NULL ? 0u : strlen(label);
    if (len == 0u || len > ISSUE_ROWS_LABEL_MAX || label[0] == '-') return false;
    return strspn(label, issue_rows_letters) == len;
}

static bool join(char *into, const char *head, const char *tail) {
    size_t head_len = strlen(head);
    size_t tail_len = strlen(tail);
    if (head_len + tail_len >= BRIEF_ROWS_TEXT_BYTES) return false;
    memcpy(into, head, head_len);
    memcpy(into + head_len, tail, tail_len + 1u);
    return true;
}

static void fill_environment(issue_rows *rows) {
    for (uint32_t index = 0; index < BRIEF_ROWS_GH_FIXED; index++) rows->environment[index] = brief_rows_gh_environment[index];
    rows->environment[BRIEF_ROWS_GH_FIXED] = rows->home;
    rows->environment[BRIEF_ROWS_GH_FIXED + 1u] = rows->config;
}

bool issue_rows_build(const issue_rows_spec *spec, issue_rows *rows) {
    if (spec == NULL || rows == NULL || !label_ok(spec->label) || !clone_rows_path_ok(spec->github)) return false;
    if (!clone_rows_path_ok(spec->home) || !clone_rows_path_ok(spec->config)) return false;
    memset(rows, 0, sizeof *rows);
    if (!join(rows->home, issue_rows_home, spec->home)) return false;
    if (!join(rows->config, issue_rows_config, spec->config)) return false;
    fill_environment(rows);
    memcpy(rows->templates, issue_rows_list, sizeof rows->templates);
    rows->templates[ISSUE_ROWS_LABEL].prefix = spec->label;
    rows->row = (procd_program){.name = issue_rows_name, .path = spec->github, .templates = rows->templates,
                                .environment = rows->environment, .template_count = ISSUE_ROWS_TEMPLATES,
                                .env_count = BRIEF_ROWS_GH_ENV};
    return true;
}
