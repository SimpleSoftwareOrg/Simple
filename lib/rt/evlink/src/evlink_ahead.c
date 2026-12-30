#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/rt/evlink/src/evlink_internal.h"

uint32_t evlink_system_record_bytes(uint16_t catalogs, uint16_t outlets) {
    uint32_t catalog_bytes = (uint32_t)catalogs * EVLINK_CATALOG_BYTES;
    uint32_t outlet_bytes = (uint32_t)outlets * EVLINK_OUTLET_BYTES;
    return EVLINK_SYSTEM_HEAD_BYTES + catalog_bytes + ((outlet_bytes + (EVLINK_ALIGN - 1)) & ~(uint32_t)(EVLINK_ALIGN - 1));
}

void evlink_ahead_forget(evlink *links) {
    links->ahead_count = 0;
    links->future.count = 0;
    links->future.bytes = 0;
    links->unsafe = 0;
}

const evlink_ahead *evlink_ahead_find(const evlink *links, uint16_t system, uint16_t scope) {
    uint16_t index;
    for (index = 0; index < links->ahead_count && index < EVLINK_AHEAD_MAX; index++) {
        const evlink_ahead *row = &links->ahead[index];
        if (row->system == system && row->scope == scope) return row;
    }
    return NULL;
}

static evlink_rc note_ahead(evlink *links, uint16_t system, const unsigned char *bytes) {
    evlink_ahead *row;
    if (links->ahead_count >= EVLINK_AHEAD_MAX) return EVLINK_CATALOG;
    row = &links->ahead[links->ahead_count];
    row->system = system;
    row->scope = core_load_le16(bytes);
    row->count = core_load_le32(bytes + EVLINK_CATALOG_ENTRIES_AT);
    memcpy(row->head, bytes + EVLINK_CATALOG_HEAD_AT, EVLINK_HEAD_BYTES);
    links->ahead_count++;
    return EVLINK_OK;
}

evlink_rc evlink_ahead_adopt(evlink *links, const evlink_listed *listed) {
    const ev_system *system = evlink_system_decl(links, listed->index);
    uint16_t index;
    if (system == NULL) return EVLINK_SYSTEMS;
    for (index = 0; index < listed->catalogs; index++) {
        const unsigned char *bytes = listed->catalog_bytes + (uint32_t)index * EVLINK_CATALOG_BYTES;
        const ev_catalog *catalog = evlink_catalog_of(system, core_load_le16(bytes));
        evlink_rc result;
        if (catalog != NULL && core_load_le32(bytes + EVLINK_CATALOG_ENTRIES_AT) <= catalog->entry_count) continue;
        result = note_ahead(links, listed->index, bytes);
        if (result != EVLINK_OK) return result;
    }
    return EVLINK_OK;
}

evlink_rc evlink_future_adopt(evlink *links, const evlink_listed *listed) {
    evlink_future *future = &links->future;
    evlink_target *target;
    if (listed->index >= EV_MAX_SYSTEMS || (uint64_t)future->bytes + listed->record_bytes > EVLINK_FUTURE_BYTES) {
        return EVLINK_CORRUPT;
    }
    memcpy(future->records + future->bytes, listed->name, listed->record_bytes);
    future->bytes += listed->record_bytes;
    future->count++;
    target = &links->targets[listed->index];
    target->next = listed->position;
    target->known = true;
    target->ready = false;
    return EVLINK_OK;
}

void evlink_put_future(evlink_writer *writer, const evlink *links) {
    const evlink_future *future = &links->future;
    uint16_t first = evlink_system_total(links);
    uint32_t done = 0;
    uint16_t index;
    for (index = 0; index < future->count && first + index < EV_MAX_SYSTEMS; index++) {
        const unsigned char *record = future->records + done;
        uint32_t bytes = evlink_system_record_bytes(core_load_le16(record + EVLINK_CATALOGS_AT),
                                                    core_load_le16(record + EVLINK_OUTLETS_AT));
        if (done + bytes > future->bytes) return;
        evlink_put_bytes(writer, record, EVLINK_POSITION_AT);
        evlink_put64(writer, links->targets[first + index].next);
        evlink_put_bytes(writer, record + EVLINK_CATALOGS_AT, bytes - EVLINK_CATALOGS_AT);
        done += bytes;
    }
}

bool evlink_is_future(const evlink *links, uint16_t system) {
    if (links == NULL || links->args.plan == NULL || links->args.replay) return false;
    return system >= evlink_system_total(links) && system < links->listed;
}

bool evlink_ahead_covers(const evlink *links, uint16_t system, uint16_t kind) {
    const evlink_ahead *row;
    uint16_t scope = kind / EV_SCOPE_KINDS;
    if (links == NULL || links->args.plan == NULL || system >= evlink_system_total(links)) return false;
    row = evlink_ahead_find(links, system, scope);
    if (row == NULL || evlink_kind_known(links, system, kind)) return false;
    return (uint32_t)(kind % EV_SCOPE_KINDS) < row->count;
}

uint16_t evlink_future_systems(const evlink *links) {
    return links == NULL ? 0 : links->future.count;
}

uint16_t evlink_ahead_catalogs(const evlink *links) {
    return links == NULL ? 0 : links->ahead_count;
}
