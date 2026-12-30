#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/bytes.h"
#include "lib/rt/evlink/src/evlink_internal.h"

void evlink_routes_from_build(evlink *links) {
    uint16_t index;
    links->route_count = 0;
    for (index = 0; index < EV_MAX_ROUTES; index++) {
        const ev_route *route = evlink_route_decl(links, index);
        if (route == NULL) break;
        links->routes[index] = (evlink_route){route->from, route->from_kind, route->into, route->into_kind, UINT64_MAX,
                                              false, false};
        links->route_count++;
    }
    links->build_routes = links->route_count;
    evlink_note_takers(links);
}

void evlink_routes_forget(evlink *links) {
    uint16_t index;
    links->route_count = links->build_routes;
    for (index = 0; index < links->route_count; index++) {
        links->routes[index].known = false;
        links->routes[index].since = UINT64_MAX;
    }
}

bool evlink_same_route(const evlink_route *left, const evlink_route *right) {
    return left->from == right->from && left->from_kind == right->from_kind && left->into == right->into &&
           left->into_kind == right->into_kind;
}

bool evlink_build_has(const evlink *links, const evlink_route *stored) {
    uint16_t index;
    for (index = 0; index < links->build_routes && index < EV_MAX_ROUTES; index++) {
        if (evlink_same_route(&links->routes[index], stored)) return true;
    }
    return false;
}

bool evlink_route_match(evlink *links, const evlink_route *stored) {
    uint16_t index;
    for (index = 0; index < links->build_routes && index < EV_MAX_ROUTES; index++) {
        evlink_route *route = &links->routes[index];
        if (route->known || !evlink_same_route(route, stored)) continue;
        route->since = stored->since;
        route->known = true;
        return true;
    }
    return false;
}

static bool newer_source(const evlink *links, const evlink_route *stored) {
    return evlink_is_future(links, stored->from) || !evlink_kind_known(links, stored->from, stored->from_kind);
}

evlink_rc evlink_route_keep(evlink *links, const evlink_route *stored) {
    evlink_route *slot;
    if (evlink_route_match(links, stored) || evlink_retired(links, stored)) return EVLINK_OK;
    if (!evlink_is_marker(stored) && !evlink_is_future(links, stored->into) && !newer_source(links, stored)) {
        if (links->unsafe < UINT16_MAX) links->unsafe++;
        return EVLINK_OK;
    }
    if (links->route_count >= EV_MAX_ROUTES) return EVLINK_ROUTES_FULL;
    slot = &links->routes[links->route_count];
    *slot = *stored;
    slot->known = true;
    slot->carried = true;
    links->route_count++;
    return EVLINK_OK;
}

static bool is_backfill(const evlink *links, uint16_t index) {
    const ev_route *route = evlink_route_decl(links, index);
    return route != NULL && route->backfill;
}

static bool known_target(const evlink *links, uint16_t target) {
    return target < EV_MAX_SYSTEMS && links->targets[target].known;
}

static uint64_t new_since(const evlink *links, uint16_t index, uint64_t end) {
    bool after_import = links->opened && evlink_floor(links) > EVLINK_FIRST_RECORD;
    if (!is_backfill(links, index) || known_target(links, links->routes[index].into) || after_import) return end;
    return evlink_floor(links);
}

void evlink_routes_place(evlink *links, uint64_t end) {
    uint16_t index;
    for (index = 0; index < links->route_count; index++) {
        if (!links->routes[index].known) links->routes[index].since = new_since(links, index, end);
    }
}

static uint64_t backfill_start(const evlink *links, uint16_t target, uint64_t end) {
    uint64_t start = end;
    uint16_t index;
    for (index = 0; index < links->route_count; index++) {
        const evlink_route *route = &links->routes[index];
        if (route->into == target && is_backfill(links, index) && route->since < start) start = route->since;
    }
    return start;
}

void evlink_targets_place(evlink *links, uint64_t end) {
    uint16_t target;
    for (target = 0; target < evlink_system_total(links); target++) {
        evlink_target *slot = &links->targets[target];
        if (slot->known) continue;
        slot->next = backfill_start(links, target, end);
        evlink_note_unread(slot, links->noted_end);
        slot->known = true;
        slot->ready = false;
    }
}

static bool takes(const evlink *links, const evlink_route *route, uint64_t offset) {
    if (route->since <= offset) return offset >= evlink_history_gate(links, route->into);
    return evlink_in_history(links, route, offset);
}

bool evlink_refusal_for(const rawfile_record *record, uint16_t target) {
    if (record->head.kind != EV_KIND_STEP_REFUSED || record->payload == NULL) return false;
    if (record->head.len < EVLINK_REFUSAL_ORIGIN_AT + sizeof(uint16_t)) return false;
    return (uint32_t)core_load_le16(record->payload + EVLINK_REFUSAL_ORIGIN_AT) == (uint32_t)target + 1u;
}

static bool route_for(const evlink *links, const rawfile_record *record, uint16_t target, uint16_t *kind) {
    uint16_t from = ev_system_place(record->system);
    uint16_t index;
    for (index = 0; index < links->route_count && index < EV_MAX_ROUTES; index++) {
        const evlink_route *route = &links->routes[index];
        if (route->carried || route->from != from || route->from_kind != record->head.kind) continue;
        if (route->into != target || evlink_is_marker(route)) continue;
        if (!takes(links, route, record->offset)) continue;
        *kind = route->into_kind;
        return true;
    }
    return false;
}

bool evlink_routed(const evlink *links, const rawfile_record *record, uint16_t target, uint16_t *kind) {
    if (links == NULL || record == NULL || kind == NULL || target >= evlink_system_total(links)) return false;
    if (record->type != RAWFILE_EVENT || record->system == 0 || (uint32_t)record->system == (uint32_t)target + 1u) return false;
    if (evlink_refusal_for(record, target)) {
        *kind = EV_KIND_STEP_REFUSED;
        return record->offset >= evlink_history_gate(links, target);
    }
    return route_for(links, record, target, kind);
}
