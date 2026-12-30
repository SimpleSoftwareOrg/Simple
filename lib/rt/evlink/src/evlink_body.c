#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evlink/src/evlink_internal.h"

_Static_assert(EVLINK_BODY_HEAD_BYTES + EVLINK_FUTURE_BYTES + EV_MAX_ROUTES * EVLINK_ROUTE_BYTES <= RAWFILE_MAX_BODY_BYTES,
               "the largest OPEN body, every route row used, fits one record");

static uint64_t outlet_bytes(uint16_t outlets) {
    return evlink_round8((uint64_t)outlets * EVLINK_OUTLET_BYTES);
}

static uint16_t merged_count(const evlink *links, uint16_t system, const ev_system *decl) {
    uint16_t count = 0;
    uint16_t scope;
    for (scope = 0; scope < EV_SCOPE_COUNT; scope++) {
        if (evlink_catalog_of(decl, scope) != NULL || evlink_ahead_find(links, system, scope) != NULL) count++;
    }
    return count;
}

static uint64_t body_size(const evlink *links) {
    uint64_t size = EVLINK_BODY_HEAD_BYTES + (uint64_t)links->route_count * EVLINK_ROUTE_BYTES + links->future.bytes;
    uint16_t system;
    for (system = 0; system < evlink_system_total(links); system++) {
        const ev_system *decl = evlink_system_decl(links, system);
        if (decl == NULL) return UINT64_MAX;
        size += evlink_system_record_bytes(merged_count(links, system, decl), evlink_outlet_count(decl));
    }
    return size;
}

void evlink_put_catalog(evlink_writer *writer, const evlink *links, const ev_catalog *catalog, uint16_t scope) {
    uint8_t head[EVCAT_HASH_BYTES] = {0};
    if (!evlink_catalog_head(links, catalog, catalog->entry_count, head)) writer->cap = 0;
    evlink_put16(writer, scope);
    evlink_put_zero(writer, EVLINK_CATALOG_ZERO_BYTES);
    evlink_put32(writer, catalog->entry_count);
    evlink_put_bytes(writer, head, EVCAT_HASH_BYTES);
}

static void put_ahead(evlink_writer *writer, const evlink_ahead *row) {
    evlink_put16(writer, row->scope);
    evlink_put_zero(writer, EVLINK_CATALOG_ZERO_BYTES);
    evlink_put32(writer, row->count);
    evlink_put_bytes(writer, row->head, EVLINK_HEAD_BYTES);
}

static void put_outlets(evlink_writer *writer, const ev_system *system) {
    uint16_t outlets = evlink_outlet_count(system);
    uint16_t index;
    for (index = 0; index < outlets; index++) evlink_put16(writer, system->outlets[index].kind);
    evlink_put_zero(writer, core_at_most_u32(outlet_bytes(outlets) - (uint64_t)outlets * EVLINK_OUTLET_BYTES, UINT32_MAX));
}

static void put_system(evlink_writer *writer, const evlink *links, uint16_t system) {
    const ev_system *decl = evlink_system_decl(links, system);
    unsigned char name[EVLINK_NAME_BYTES];
    uint16_t scope;
    evlink_name_field(decl->name, name);
    evlink_put_bytes(writer, name, EVLINK_NAME_BYTES);
    evlink_put64(writer, links->targets[system].next);
    evlink_put16(writer, merged_count(links, system, decl));
    evlink_put16(writer, evlink_outlet_count(decl));
    evlink_put_zero(writer, EVLINK_SYSTEM_ZERO_BYTES);
    for (scope = 0; scope < EV_SCOPE_COUNT; scope++) {
        const evlink_ahead *row = evlink_ahead_find(links, system, scope);
        const ev_catalog *catalog = evlink_catalog_of(decl, scope);
        if (row != NULL) put_ahead(writer, row);
        else if (catalog != NULL) evlink_put_catalog(writer, links, catalog, scope);
    }
    put_outlets(writer, decl);
}

static uint16_t plus_one(uint16_t value) { value++; return value; }

void evlink_put_route(evlink_writer *writer, const evlink_route *route) {
    evlink_put16(writer, plus_one(route->from));
    evlink_put16(writer, route->from_kind);
    evlink_put16(writer, plus_one(route->into));
    evlink_put16(writer, route->into_kind);
    evlink_put64(writer, route->since);
}

uint32_t evlink_body(const evlink *links, unsigned char *body, uint32_t cap) {
    evlink_writer writer = {body, cap, 0};
    uint64_t size;
    uint16_t index;
    if (links == NULL || body == NULL) return 0;
    size = body_size(links);
    if (size > cap || size > RAWFILE_MAX_BODY_BYTES) return 0;
    evlink_put16(&writer, links->future.count > 0 ? links->listed : evlink_system_total(links));
    evlink_put16(&writer, links->route_count);
    evlink_put_zero(&writer, EVLINK_HEAD_ZERO_BYTES);
    evlink_put64(&writer, links->starts);
    for (index = 0; index < evlink_system_total(links); index++) put_system(&writer, links, index);
    evlink_put_future(&writer, links);
    for (index = 0; index < links->route_count; index++) evlink_put_route(&writer, &links->routes[index]);
    return writer.position == size ? core_at_most_u32(size, UINT32_MAX) : 0;
}
