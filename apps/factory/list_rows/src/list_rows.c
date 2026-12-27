#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/clone_rows/clone_rows.h"
#include "apps/factory/list_rows/list_rows.h"

const char list_rows_name[] = "gh-issues";
const char list_rows_label[] = "factory";

static const char list_rows_home[] = "HOME=";
static const char list_rows_config[] = "GH_CONFIG_DIR=";
static const char list_rows_letters[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-";

static const procd_template list_rows_list[LIST_ROWS_TEMPLATES] = {
    {.prefix = "issue"}, {.prefix = "list"}, {.prefix = "--repo"}, {.prefix = NULL},
    {.prefix = "--state"}, {.prefix = "open"}, {.prefix = "--label"}, {.prefix = list_rows_label},
    {.prefix = "--limit"}, {.prefix = "40"}, {.prefix = "--json"}, {.prefix = "number,title"},
    {.prefix = "--jq"}, {.prefix = ".[] | \"\\(.number)\\t\\(.title)\""}};

bool list_rows_label_ok(const char *label) {
    size_t len = label == NULL ? 0u : strlen(label);
    if (len == 0u || len > LIST_ROWS_LABEL_MAX || label[0] == '-') return false;
    return strspn(label, list_rows_letters) == len;
}

static bool join(char *into, const char *head, const char *tail) {
    size_t head_len = strlen(head);
    size_t tail_len = strlen(tail);
    if (head_len + tail_len >= BRIEF_ROWS_TEXT_BYTES) return false;
    memcpy(into, head, head_len);
    memcpy(into + head_len, tail, tail_len + 1u);
    return true;
}

static void fill_environment(list_rows *rows) {
    for (uint32_t index = 0; index < BRIEF_ROWS_GH_FIXED; index++) rows->environment[index] = brief_rows_gh_environment[index];
    rows->environment[BRIEF_ROWS_GH_FIXED] = rows->home;
    rows->environment[BRIEF_ROWS_GH_FIXED + 1u] = rows->config;
}

bool list_rows_build(const list_rows_spec *spec, list_rows *rows) {
    if (spec == NULL || rows == NULL || !list_rows_label_ok(spec->label) || !clone_rows_path_ok(spec->github)) return false;
    if (!clone_rows_repository_ok(spec->repository)) return false;
    if (!clone_rows_path_ok(spec->home) || !clone_rows_path_ok(spec->config)) return false;
    memset(rows, 0, sizeof *rows);
    if (!join(rows->home, list_rows_home, spec->home)) return false;
    if (!join(rows->config, list_rows_config, spec->config)) return false;
    fill_environment(rows);
    memcpy(rows->templates, list_rows_list, sizeof rows->templates);
    rows->templates[LIST_ROWS_REPOSITORY].prefix = spec->repository;
    rows->templates[LIST_ROWS_LABEL].prefix = spec->label;
    rows->row = (procd_program){.name = list_rows_name, .path = spec->github, .templates = rows->templates,
                                .environment = rows->environment, .template_count = LIST_ROWS_TEMPLATES,
                                .env_count = BRIEF_ROWS_GH_ENV};
    return true;
}
