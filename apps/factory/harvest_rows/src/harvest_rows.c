#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/container/container_policy.h"
#include "apps/factory/harvest_rows/harvest_rows.h"

const char harvest_rows_program[] = "docker-harvest";
const char harvest_rows_again_program[] = "docker-harvest-again";
const char harvest_rows_clear_program[] = "docker-harvest-clear";
const char harvest_rows_agent_program[] = "docker-agent-clear";

enum { HARVEST_LEAST_PIECES = 2 };

static const char harvest_suffix[] = "-harvest";
static const char harvest_name_flag[] = "--name=";
static const char harvest_second[] = "-2";
static const char *const harvest_clear_words[HARVEST_ROWS_CLEAR - 1] = {"rm", "-f"};
static const char *const harvest_command[] = {"factory-harvest"};

static bool take_mounts(const container_spec *run, harvest_rows *rows, uint32_t *count) {
    *count = 0;
    if (run->mount_count > CONTAINER_MOUNTS_MAX || (run->mount_count > 0u && run->mounts == NULL)) return false;
    for (uint32_t index = 0; index < run->mount_count; index++) {
        const container_mount *mount = &run->mounts[index];
        if (mount->target == NULL) return false;
        if (container_place_private(mount->target)) continue;
        rows->mounts[*count] = *mount;
        *count += 1u;
    }
    return true;
}

static bool take_prefix(const char *run_prefix, harvest_rows *rows) {
    size_t len = run_prefix == NULL ? 0u : strlen(run_prefix);
    if (len == 0u || len + sizeof harvest_suffix > sizeof rows->prefix) return false;
    memcpy(rows->prefix, run_prefix, len);
    memcpy(rows->prefix + len, harvest_suffix, sizeof harvest_suffix);
    return true;
}

static uint32_t take_templates(harvest_rows *rows) {
    uint32_t ids = 0;
    for (uint32_t index = 1; index < rows->list.count; index++) {
        const container_piece *piece = &rows->list.pieces[index];
        bool numbered = piece->slot == CONTAINER_RUN_ID;
        rows->templates[index - 1u] = (procd_template){.prefix = piece->prefix, .suffix = piece->suffix,
                                                       .slot = numbered ? PROCD_SLOT_UINT : PROCD_SLOT_NONE,
                                                       .source = PROCD_FROM_REQUEST};
        ids += numbered ? 1u : 0u;
    }
    return ids;
}

static bool take_list(const container_spec *run, harvest_rows *rows) {
    container_spec spec = *run;
    if (!take_mounts(run, rows, &spec.mount_count) || !take_prefix(run->prefix, rows)) return false;
    spec.mounts = rows->mounts;
    spec.prefix = rows->prefix;
    spec.env_file = NULL;
    spec.offline = true;
    spec.command = harvest_command;
    spec.command_count = 1u;
    spec.memory_bytes = (uint64_t)HARVEST_ROWS_MEMORY_MIB * HARVEST_ROWS_MIB;
    return container_harvest_list(&spec, &rows->list);
}

static bool take_row(const container_spec *run, harvest_rows *rows) {
    uint32_t count;
    if (!take_list(run, rows)) return false;
    count = rows->list.count;
    if (count < HARVEST_LEAST_PIECES || count - 1u > PROCD_TEMPLATES_MAX || take_templates(rows) != HARVEST_ROWS_IDS) return false;
    rows->row = (procd_program){.name = harvest_rows_program, .path = rows->list.pieces[0].prefix,
                                .templates = rows->templates, .template_count = count - 1u};
    return true;
}

static uint32_t name_template(const harvest_rows *rows) {
    size_t flag = sizeof harvest_name_flag - 1u;
    for (uint32_t index = 0; index < rows->row.template_count; index++) {
        if (strncmp(rows->templates[index].prefix, harvest_name_flag, flag) == 0) return index;
    }
    return rows->row.template_count;
}

static void take_again(harvest_rows *rows, uint32_t name) {
    memcpy(rows->again_templates, rows->templates, sizeof rows->again_templates);
    rows->again_templates[name].suffix = harvest_second;
    rows->again = rows->row;
    rows->again.name = harvest_rows_again_program;
    rows->again.templates = rows->again_templates;
}

static void take_clear(harvest_rows *rows, uint32_t name) {
    for (uint32_t index = 0; index + 1u < HARVEST_ROWS_CLEAR; index++) {
        rows->clear_templates[index] = (procd_template){.prefix = harvest_clear_words[index], .source = PROCD_FROM_REQUEST};
    }
    rows->clear_templates[HARVEST_ROWS_CLEAR - 1] = rows->templates[name];
    rows->clear_templates[HARVEST_ROWS_CLEAR - 1].prefix += sizeof harvest_name_flag - 1u;
    rows->clear_templates[HARVEST_ROWS_CLEAR] = rows->clear_templates[HARVEST_ROWS_CLEAR - 1];
    rows->clear_templates[HARVEST_ROWS_CLEAR].suffix = harvest_second;
    rows->clear = (procd_program){.name = harvest_rows_clear_program, .path = rows->row.path,
                                  .templates = rows->clear_templates, .template_count = HARVEST_ROWS_CLEAR_BOTH};
}

static void take_agent_clear(const char *prefix, harvest_rows *rows) {
    size_t len = strlen(prefix);
    memcpy(rows->agent_name, prefix, len);
    memcpy(rows->agent_name + len, "-", sizeof "-");
    memcpy(rows->agent_templates, rows->clear_templates, sizeof rows->agent_templates);
    rows->agent_templates[HARVEST_ROWS_CLEAR - 1].prefix = rows->agent_name;
    rows->agent_clear = rows->clear;
    rows->agent_clear.name = harvest_rows_agent_program;
    rows->agent_clear.templates = rows->agent_templates;
    rows->agent_clear.template_count = HARVEST_ROWS_CLEAR;
}

static bool take_second_rows(harvest_rows *rows) {
    uint32_t name = name_template(rows);
    if (name >= rows->row.template_count) return false;
    take_again(rows, name);
    take_clear(rows, name);
    return true;
}

bool harvest_rows_build(const container_spec *run, harvest_rows *rows) {
    bool built;
    if (run == NULL || rows == NULL) return false;
    memset(rows, 0, sizeof *rows);
    built = take_row(run, rows) && take_second_rows(rows);
    if (built) take_agent_clear(run->prefix, rows);
    if (!built) memset(rows, 0, sizeof *rows);
    return built;
}
