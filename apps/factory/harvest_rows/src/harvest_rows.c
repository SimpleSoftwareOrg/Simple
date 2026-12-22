#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/harvest_rows/harvest_rows.h"

const char harvest_rows_program[] = "docker-harvest";

static const char harvest_key_place[] = "/run/factory/model.key";
static const char harvest_suffix[] = "-harvest";
static const char *const harvest_command[] = {"factory-harvest"};

static bool take_mounts(const container_spec *run, harvest_rows *rows, uint32_t *count) {
    *count = 0;
    if (run->mount_count > CONTAINER_MOUNTS_MAX || (run->mount_count > 0u && run->mounts == NULL)) return false;
    for (uint32_t index = 0; index < run->mount_count; index++) {
        const container_mount *mount = &run->mounts[index];
        if (mount->target == NULL) return false;
        if (strcmp(mount->target, harvest_key_place) == 0) continue;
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
    spec.command = harvest_command;
    spec.command_count = 1u;
    return container_run_list(&spec, &rows->list);
}

static bool take_row(const container_spec *run, harvest_rows *rows) {
    uint32_t count;
    if (!take_list(run, rows)) return false;
    count = rows->list.count;
    if (count < 2u || count - 1u > PROCD_TEMPLATES_MAX || take_templates(rows) != HARVEST_ROWS_IDS) return false;
    rows->row = (procd_program){.name = harvest_rows_program, .path = rows->list.pieces[0].prefix,
                                .templates = rows->templates, .template_count = count - 1u};
    return true;
}

bool harvest_rows_build(const container_spec *run, harvest_rows *rows) {
    bool built;
    if (run == NULL || rows == NULL) return false;
    memset(rows, 0, sizeof *rows);
    built = take_row(run, rows);
    if (!built) memset(rows, 0, sizeof *rows);
    return built;
}
