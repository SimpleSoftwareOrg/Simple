#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/src/evhost_internal.h"

enum {
    LISTED_CATALOGS_AT = 56,
    LISTED_OUTLETS_AT = 58,
    LISTED_HEAD_BYTES = 64,
    LISTED_CATALOG_BYTES = 40,
    LISTED_OUTLET_BYTES = 2
};

bool evhost_skip_rule_holds(const evhost_config *config) {
    if (config->skip_rule == EVHOST_SKIP_LISTED) return config->skip_kinds != NULL || config->skip_kind_count == 0;
    return config->skip_rule == EVHOST_SKIP_ALL || config->skip_rule == EVHOST_SKIP_NONE;
}

bool evhost_skip_allowed(const evhost_config *config, uint16_t system, uint16_t kind) {
    if (config->skip_rule != EVHOST_SKIP_LISTED) return config->skip_rule == EVHOST_SKIP_ALL;
    for (uint16_t index = 0; index < config->skip_kind_count; index++) {
        const evhost_skip_kind *listed = &config->skip_kinds[index];
        if (listed->system == system && listed->kind == kind) return true;
    }
    return false;
}

void evhost_skip_forget(evhost *host) {
    memset(host->skipped_kinds, 0, sizeof host->skipped_kinds);
    host->skipped_kind_count = 0;
    host->more_skipped_kinds = false;
}

static uint32_t load16(const unsigned char *bytes) {
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8;
}

static uint32_t listed_bytes(const unsigned char *listed) {
    uint32_t catalogs = load16(listed + LISTED_CATALOGS_AT) * LISTED_CATALOG_BYTES;
    uint32_t outlets = load16(listed + LISTED_OUTLETS_AT) * LISTED_OUTLET_BYTES;
    return LISTED_HEAD_BYTES + catalogs + (outlets + EVHOST_ALIGN - 1u) / EVHOST_ALIGN * EVHOST_ALIGN;
}

static void name_future(const evhost *host, uint16_t system, char *name) {
    const evlink_future *future = &host->links.future;
    uint32_t place = 0;
    for (uint16_t index = evplan_system_count(&host->plan); index < system; index++) {
        place += listed_bytes(future->records + place);
    }
    memcpy(name, future->records + place, EVHOST_NAME_BYTES);
}

static void name_known(const evhost *host, uint16_t system, char *name) {
    const char *declared = host->config.application->systems[system]->name;
    for (uint32_t index = 0; index < EV_MAX_NAME_BYTES && declared[index] != '\0'; index++) name[index] = declared[index];
}

static evhost_skipped *skipped_row(evhost *host, uint16_t system, uint16_t kind) {
    for (uint16_t index = 0; index < host->skipped_kind_count; index++) {
        evhost_skipped *row = &host->skipped_kinds[index];
        if (row->system == system && row->kind == kind) return row;
    }
    return NULL;
}

static evhost_skipped *add_row(evhost *host, uint16_t system, uint16_t kind) {
    evhost_skipped *row = &host->skipped_kinds[host->skipped_kind_count++];
    row->system = system;
    row->kind = kind;
    if (system < evplan_system_count(&host->plan)) name_known(host, system, row->system_name);
    else name_future(host, system, row->system_name);
    return row;
}

void evhost_skip_note(evhost *host, uint16_t system, uint16_t kind) {
    evhost_skipped *row = skipped_row(host, system, kind);
    if (row == NULL && host->skipped_kind_count == EVHOST_MAX_SKIPPED_KINDS) {
        host->more_skipped_kinds = true;
        return;
    }
    if (row == NULL) row = add_row(host, system, kind);
    row->count++;
}
