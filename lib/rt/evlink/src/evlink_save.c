#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evlink/src/evlink_internal.h"

_Static_assert(EVLINK_SAVED_HEAD_BYTES + EVLINK_SAVED_END_BYTES +
                       EV_MAX_SYSTEMS * (EVLINK_SAVED_SYSTEM_BYTES + 7 * EVLINK_CATALOG_BYTES +
                                         EVLINK_SAVED_TARGET_BYTES + EVLINK_SAVED_NOTE_BYTES +
                                         2 * (((EV_MAX_OUTLETS + 1) * EVLINK_OUTLET_BYTES + 7) & ~7)) +
                       EVLINK_AHEAD_MAX * EVLINK_SAVED_AHEAD_BYTES + EV_MAX_ROUTES * EVLINK_ROUTE_BYTES ==
                   EVLINK_SAVED_MOST,
               "EVLINK_SAVED_MOST equals the largest saved state");
_Static_assert(sizeof(void *) != 8 || sizeof(evlink) == 55744,
               "review evlink_save and evlink_load when evlink changes");

uint32_t evlink_outlets_bytes(uint16_t count) {
    return (EVLINK_OUTLET_BYTES * ((uint32_t)count + 1u) + (EVLINK_ALIGN - 1)) & ~(uint32_t)(EVLINK_ALIGN - 1);
}

static uint64_t saved_size(const evlink *links) {
    uint64_t size = EVLINK_SAVED_HEAD_BYTES + EVLINK_SAVED_END_BYTES + (uint64_t)links->future.bytes +
                    (uint64_t)links->listed * (EVLINK_SAVED_TARGET_BYTES + EVLINK_SAVED_NOTE_BYTES);
    uint16_t system;
    size += (uint64_t)links->ahead_count * EVLINK_SAVED_AHEAD_BYTES + (uint64_t)links->route_count * EVLINK_ROUTE_BYTES;
    for (system = 0; system < evlink_system_total(links); system++) {
        const ev_system *decl = evlink_system_decl(links, system);
        if (decl == NULL) return UINT64_MAX;
        if (links->latest[system].count > EV_MAX_OUTLETS || links->prior[system].count > EV_MAX_OUTLETS) {
            return UINT64_MAX;
        }
        size += EVLINK_SAVED_SYSTEM_BYTES + (uint64_t)evlink_catalog_count(decl) * EVLINK_CATALOG_BYTES;
        size += evlink_outlets_bytes(links->latest[system].count) + evlink_outlets_bytes(links->prior[system].count);
    }
    return size;
}

static void put_head(evlink_writer *writer, const evlink *links) {
    evlink_put16(writer, EVLINK_SAVED_VERSION);
    evlink_put16(writer, 0);
    evlink_put16(writer, evlink_system_total(links));
    evlink_put16(writer, links->build_routes);
    evlink_put16(writer, links->route_count);
    evlink_put16(writer, links->ahead_count);
    evlink_put16(writer, links->listed);
    evlink_put16(writer, links->unsafe);
    evlink_put16(writer, links->import_state);
    evlink_put16(writer, links->stepped_since_open ? 1u : 0u);
    evlink_put_zero(writer, EVLINK_SAVED_ZERO_BYTES);
    evlink_put64(writer, links->starts);
    evlink_put64(writer, links->import_end);
    evlink_put64(writer, links->opened_at);
    evlink_put64(writer, links->last_step_group);
}

static void put_system(evlink_writer *writer, const evlink *links, uint16_t system) {
    const ev_system *decl = evlink_system_decl(links, system);
    unsigned char name[EVLINK_NAME_BYTES];
    uint16_t scope;
    evlink_name_field(decl->name, name);
    evlink_put_bytes(writer, name, EVLINK_NAME_BYTES);
    evlink_put16(writer, evlink_catalog_count(decl));
    evlink_put_zero(writer, EVLINK_SAVED_SYSTEM_ZERO_BYTES);
    for (scope = 0; scope < EV_SCOPE_COUNT; scope++) {
        const ev_catalog *catalog = evlink_catalog_of(decl, scope);
        if (catalog != NULL) evlink_put_catalog(writer, links, catalog, scope);
    }
}

static void put_targets(evlink_writer *writer, const evlink *links) {
    uint16_t target;
    for (target = 0; target < links->listed && target < EV_MAX_SYSTEMS; target++) {
        evlink_put64(writer, links->targets[target].next);
        evlink_put64(writer, links->targets[target].listed_at);
    }
}

static void put_outlets(evlink_writer *writer, const evlink_outlets *outlets) {
    uint32_t used = EVLINK_OUTLET_BYTES * ((uint32_t)outlets->count + 1u);
    uint16_t index;
    evlink_put16(writer, outlets->count);
    for (index = 0; index < outlets->count && index < EV_MAX_OUTLETS; index++) {
        evlink_put16(writer, outlets->kinds[index]);
    }
    evlink_put_zero(writer, evlink_outlets_bytes(outlets->count) - used);
}

static void put_ahead(evlink_writer *writer, const evlink *links) {
    uint16_t index;
    for (index = 0; index < links->ahead_count && index < EVLINK_AHEAD_MAX; index++) {
        const evlink_ahead *row = &links->ahead[index];
        evlink_put16(writer, row->system);
        evlink_put16(writer, row->scope);
        evlink_put32(writer, row->count);
        evlink_put_bytes(writer, row->head, EVLINK_HEAD_BYTES);
    }
}

static void put_notes(evlink_writer *writer, const evlink *links) {
    uint16_t target;
    evlink_put64(writer, links->noted_end);
    for (target = 0; target < links->listed && target < EV_MAX_SYSTEMS; target++) {
        evlink_put64(writer, links->targets[target].first);
        evlink_put64(writer, links->targets[target].last);
    }
}

static void write_all(evlink_writer *writer, const evlink *links) {
    uint16_t index;
    put_head(writer, links);
    for (index = 0; index < evlink_system_total(links); index++) put_system(writer, links, index);
    evlink_put_bytes(writer, links->future.records, links->future.bytes);
    put_targets(writer, links);
    for (index = 0; index < evlink_system_total(links); index++) {
        put_outlets(writer, &links->latest[index]);
        put_outlets(writer, &links->prior[index]);
    }
    put_ahead(writer, links);
    for (index = 0; index < links->route_count && index < EV_MAX_ROUTES; index++) {
        evlink_put_route(writer, &links->routes[index]);
    }
    put_notes(writer, links);
}

uint32_t evlink_save(const evlink *links, unsigned char *bytes, uint32_t cap) {
    evlink_writer writer = {bytes, cap, 0};
    uint64_t size;
    if (links == NULL || bytes == NULL || links->args.plan == NULL || links->args.replay || links->begun) return 0;
    size = saved_size(links);
    if (size > cap) return 0;
    write_all(&writer, links);
    return writer.position == size ? writer.position : 0;
}
