#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/rt/evlink/src/evlink_internal.h"

static evlink_rc check_catalog(const evlink *links, const ev_catalog *catalog, uint16_t scope,
                               const unsigned char *stored) {
    uint8_t head[EVLINK_HEAD_BYTES];
    if (stored == NULL || core_load_le16(stored + EVLINK_CATALOG_ZERO_AT) != 0) return EVLINK_CORRUPT;
    if (core_load_le16(stored) != scope || core_load_le32(stored + EVLINK_CATALOG_ENTRIES_AT) != catalog->entry_count) return EVLINK_CATALOG;
    if (!evlink_catalog_head(links, catalog, catalog->entry_count, head)) return EVLINK_CATALOG;
    return memcmp(head, stored + EVLINK_CATALOG_HEAD_AT, EVLINK_HEAD_BYTES) == 0 ? EVLINK_OK : EVLINK_CATALOG;
}

static evlink_rc check_system(const evlink *links, evlink_reader *reader, uint16_t system) {
    const ev_system *decl = evlink_system_decl(links, system);
    const unsigned char *name = evlink_read_bytes(reader, EVLINK_NAME_BYTES);
    uint16_t count = evlink_read16(reader);
    evlink_rc result;
    uint16_t scope;
    evlink_read_zero(reader, EVLINK_SAVED_SYSTEM_ZERO_BYTES);
    if (reader->broken || name == NULL) return EVLINK_CORRUPT;
    if (decl == NULL) return EVLINK_SYSTEMS;
    result = evlink_check_name(decl, name);
    if (result != EVLINK_OK) return result;
    if (count != evlink_catalog_count(decl)) return EVLINK_CATALOG;
    for (scope = 0; result == EVLINK_OK && scope < EV_SCOPE_COUNT; scope++) {
        const ev_catalog *catalog = evlink_catalog_of(decl, scope);
        if (catalog != NULL) result = check_catalog(links, catalog, scope, evlink_read_bytes(reader, EVLINK_CATALOG_BYTES));
    }
    return result;
}

evlink_rc evlink_load_systems(evlink *links, evlink_reader *reader) {
    evlink_rc result = EVLINK_OK;
    uint16_t system;
    for (system = 0; result == EVLINK_OK && system < evlink_system_total(links); system++) {
        result = check_system(links, reader, system);
    }
    return result;
}

evlink_rc evlink_load_future(evlink *links, evlink_reader *reader) {
    evlink_pass pass = {.links = links};
    evlink_listed listed;
    evlink_rc result = EVLINK_OK;
    for (listed.index = evlink_system_total(links); result == EVLINK_OK && listed.index < links->listed;
         listed.index++) {
        result = evlink_read_system(reader, &listed);
        if (result == EVLINK_OK && listed.name[EVLINK_NAME_BYTES - 1u] != 0) result = EVLINK_CORRUPT;
        if (result == EVLINK_OK) result = evlink_check_catalogs(&pass, NULL, &listed);
        if (result == EVLINK_OK) result = evlink_future_adopt(links, &listed);
    }
    return result;
}

static bool target_place_sound(const evlink *links, uint16_t target, uint64_t next, uint64_t listed_at) {
    if (!evlink_place_fits(next)) return false;
    if (target >= evlink_system_total(links)) return listed_at == 0;
    return evlink_place_fits(listed_at) && listed_at <= links->opened_at && next >= listed_at;
}

evlink_rc evlink_load_places(evlink *links, evlink_reader *reader) {
    uint16_t target;
    for (target = 0; target < links->listed; target++) {
        uint64_t next = evlink_read64(reader);
        uint64_t listed_at = evlink_read64(reader);
        if (reader->broken || !target_place_sound(links, target, next, listed_at)) return EVLINK_CORRUPT;
        links->targets[target].next = next;
        links->targets[target].listed_at = listed_at;
        links->targets[target].known = true;
    }
    return EVLINK_OK;
}

static bool note_sound(const evlink *links, uint16_t target, uint64_t first, uint64_t last) {
    if (first == 0 && last == 0) return true;
    if (target >= evlink_system_total(links) || !evlink_place_fits(first) || !evlink_place_fits(last)) return false;
    return first <= last && last < links->noted_end;
}

evlink_rc evlink_load_notes(evlink *links, evlink_reader *reader) {
    uint16_t target;
    links->noted_end = evlink_read64(reader);
    if (reader->broken || (links->noted_end != 0 && !evlink_place_fits(links->noted_end))) return EVLINK_CORRUPT;
    if (links->noted_end < links->opened_at) return EVLINK_CORRUPT;
    for (target = 0; target < links->listed; target++) {
        uint64_t first = evlink_read64(reader);
        uint64_t last = evlink_read64(reader);
        if (reader->broken || !note_sound(links, target, first, last)) return EVLINK_CORRUPT;
        links->targets[target].first = first;
        links->targets[target].last = last;
    }
    return EVLINK_OK;
}

static evlink_rc load_outlet_set(evlink_reader *reader, evlink_outlets *outlets) {
    uint16_t count = evlink_read16(reader);
    uint16_t index;
    uint32_t used = EVLINK_OUTLET_BYTES * ((uint32_t)count + 1u);
    if (reader->broken || count > EV_MAX_OUTLETS) return EVLINK_CORRUPT;
    outlets->count = count;
    for (index = 0; index < count; index++) outlets->kinds[index] = evlink_read16(reader);
    evlink_read_zero(reader, evlink_outlets_bytes(count) - used);
    return reader->broken ? EVLINK_CORRUPT : EVLINK_OK;
}

evlink_rc evlink_load_outlets(evlink *links, evlink_reader *reader) {
    evlink_rc result = EVLINK_OK;
    uint16_t system;
    for (system = 0; result == EVLINK_OK && system < evlink_system_total(links); system++) {
        result = load_outlet_set(reader, &links->latest[system]);
        if (result == EVLINK_OK) result = load_outlet_set(reader, &links->prior[system]);
    }
    return result;
}

static bool ahead_row_sound(const evlink *links, const evlink_ahead *row, uint32_t *previous) {
    const ev_system *decl;
    const ev_catalog *catalog;
    uint32_t order;
    if (row->system >= evlink_system_total(links) || row->system >= links->listed) return false;
    if (row->scope >= EV_SCOPE_COUNT || row->count > EV_MAX_ENTRIES) return false;
    order = (uint32_t)row->system * EV_SCOPE_COUNT + row->scope;
    if (order < *previous) return false;
    *previous = order + 1u;
    decl = evlink_system_decl(links, row->system);
    catalog = decl == NULL ? NULL : evlink_catalog_of(decl, row->scope);
    return catalog == NULL || catalog->entry_count < row->count;
}

static evlink_rc load_ahead_row(evlink *links, evlink_reader *reader, uint32_t *previous, evlink_ahead *row) {
    const unsigned char *bytes = evlink_read_bytes(reader, EVLINK_SAVED_AHEAD_BYTES);
    if (bytes == NULL) return EVLINK_CORRUPT;
    row->system = core_load_le16(bytes);
    row->scope = core_load_le16(bytes + EVLINK_SAVED_AHEAD_SCOPE_AT);
    row->count = core_load_le32(bytes + EVLINK_SAVED_AHEAD_COUNT_AT);
    if (!ahead_row_sound(links, row, previous)) return EVLINK_CORRUPT;
    memcpy(row->head, bytes + EVLINK_SAVED_AHEAD_HEAD_AT, EVLINK_HEAD_BYTES);
    return EVLINK_OK;
}

evlink_rc evlink_load_ahead(evlink *links, evlink_reader *reader, const evlink_saved *saved) {
    uint32_t previous = 0;
    uint16_t index;
    if (saved->ahead > EVLINK_AHEAD_MAX) return EVLINK_CORRUPT;
    for (index = 0; index < saved->ahead; index++) {
        evlink_rc result = load_ahead_row(links, reader, &previous, &links->ahead[index]);
        if (result != EVLINK_OK) return result;
    }
    links->ahead_count = saved->ahead;
    return EVLINK_OK;
}

static evlink_rc own_route(evlink *links, uint16_t index, const evlink_route *stored) {
    evlink_route *route = &links->routes[index];
    if (!evlink_same_route(route, stored)) return EVLINK_SYSTEMS;
    route->since = stored->since;
    route->known = stored->since != UINT64_MAX;
    return EVLINK_OK;
}

static bool since_sound(const evlink *links, uint16_t index, uint64_t since) {
    if (index < links->build_routes && since == UINT64_MAX) return true;
    return evlink_place_fits(since) && since <= links->opened_at;
}

static evlink_rc load_route_row(evlink *links, evlink_reader *reader, uint16_t index, uint16_t systems) {
    evlink_route stored;
    evlink_rc result = evlink_read_route(reader, systems, &stored);
    if (result != EVLINK_OK || !since_sound(links, index, stored.since)) return EVLINK_CORRUPT;
    return index < links->build_routes ? own_route(links, index, &stored) : evlink_route_keep(links, &stored);
}

evlink_rc evlink_load_routes(evlink *links, evlink_reader *reader, const evlink_saved *saved) {
    uint16_t total = evlink_system_total(links);
    uint16_t systems = links->listed > total ? links->listed : total;
    uint16_t index;
    if (saved->build_routes != links->build_routes) return EVLINK_SYSTEMS;
    if (saved->routes < links->build_routes || saved->routes > EV_MAX_ROUTES) return EVLINK_CORRUPT;
    for (index = 0; index < saved->routes; index++) {
        evlink_rc result = load_route_row(links, reader, index, systems);
        if (result != EVLINK_OK) return result;
    }
    return links->route_count == saved->routes ? EVLINK_OK : EVLINK_CORRUPT;
}
