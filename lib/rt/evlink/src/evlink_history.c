#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evlink/src/evlink_internal.h"

enum { NO_PARTNER = UINT16_MAX };

bool evlink_is_marker(const evlink_route *route) {
    return route->into_kind == EV_NO_KIND;
}

static bool marks(const evlink_route *marker, const evlink_route *route) {
    if (!evlink_is_marker(marker) || evlink_is_marker(route)) return false;
    return marker->from == route->from && marker->from_kind == route->from_kind && marker->into == route->into;
}

static uint16_t partner_index(const evlink *links, const evlink_route *marker) {
    uint16_t index;
    for (index = 0; index < links->route_count && index < EV_MAX_ROUTES; index++) {
        if (marks(marker, &links->routes[index])) return index;
    }
    return NO_PARTNER;
}

static bool active(const evlink_route *marker) {
    return marker->since > EVLINK_FIRST_RECORD;
}

static bool marked(const evlink *links, const evlink_route *route, bool open_only) {
    uint16_t index;
    for (index = 0; index < links->route_count && index < EV_MAX_ROUTES; index++) {
        const evlink_route *marker = &links->routes[index];
        if (marks(marker, route) && (!open_only || active(marker))) return true;
    }
    return false;
}

bool evlink_history_open(const evlink *links, const evlink_route *route) {
    return marked(links, route, true);
}

bool evlink_in_history(const evlink *links, const evlink_route *route, uint64_t offset) {
    if (offset < EVLINK_FIRST_RECORD || offset >= route->since || route->since == UINT64_MAX) return false;
    return marked(links, route, true);
}

bool evlink_history_target(const evlink *links, uint16_t target) {
    uint16_t index;
    for (index = 0; index < links->route_count && index < EV_MAX_ROUTES; index++) {
        if (evlink_is_marker(&links->routes[index]) && links->routes[index].into == target) return true;
    }
    return false;
}

uint64_t evlink_history_gate(const evlink *links, uint16_t target) {
    uint64_t gate = 0;
    uint16_t index;
    for (index = 0; index < links->route_count && index < EV_MAX_ROUTES; index++) {
        const evlink_route *marker = &links->routes[index];
        if (!evlink_is_marker(marker) || marker->into != target || marker->since <= gate) continue;
        if (active(marker)) gate = marker->since;
    }
    return gate;
}

static bool marked_target(const evlink *links, uint16_t target) {
    uint16_t index;
    for (index = 0; index < links->route_count && index < EV_MAX_ROUTES; index++) {
        const evlink_route *marker = &links->routes[index];
        if (evlink_is_marker(marker) && marker->into == target && active(marker)) return true;
    }
    return false;
}

static bool caught_up(evlink *links, uint16_t target) {
    evlink_target *slot;
    uint64_t gate;
    evlink_rc result;
    if (target >= evlink_system_total(links) || !links->targets[target].known) return false;
    slot = &links->targets[target];
    gate = evlink_history_gate(links, target);
    if (slot->next >= gate) return true;
    result = evlink_find(links, target, NULL);
    slot->ready = false;
    if (result == EVLINK_END) return true;
    return result == EVLINK_OK && slot->next >= gate;
}

void evlink_history_done(evlink *links) {
    uint16_t index;
    for (index = 0; index < links->route_count && index < EV_MAX_ROUTES; index++) {
        evlink_route *marker = &links->routes[index];
        uint16_t partner;
        if (!evlink_is_marker(marker) || !active(marker) || !caught_up(links, marker->into)) continue;
        partner = partner_index(links, marker);
        if (partner != NO_PARTNER && !links->routes[partner].carried) links->routes[partner].since = EVLINK_FIRST_RECORD;
        marker->since = EVLINK_FIRST_RECORD;
    }
}

static bool startable(const evlink *links, uint16_t index, uint16_t target) {
    const evlink_route *route = &links->routes[index];
    const ev_route *decl = evlink_route_decl(links, index);
    if (decl == NULL || !decl->backfill || route->carried || route->into != target) return false;
    if (marked(links, route, false)) return false;
    return route->since > evlink_floor(links) && route->since != UINT64_MAX;
}

static evlink_rc add_marker(evlink *links, const evlink_route *route, uint64_t gate) {
    if (links->route_count >= EV_MAX_ROUTES) return EVLINK_BACKFILL;
    links->routes[links->route_count] = (evlink_route){route->from, route->from_kind, route->into, EV_NO_KIND, gate, true, true};
    links->route_count++;
    return EVLINK_OK;
}

static evlink_rc start_target(evlink *links, uint16_t target) {
    evlink_target *slot = &links->targets[target];
    bool started = false;
    uint16_t index;
    for (index = 0; index < links->build_routes && index < EV_MAX_ROUTES; index++) {
        if (!startable(links, index, target)) continue;
        if (add_marker(links, &links->routes[index], slot->next) != EVLINK_OK) return EVLINK_BACKFILL;
        if (slot->next == EVLINK_FIRST_RECORD) links->routes[index].since = EVLINK_FIRST_RECORD;
        started = true;
    }
    if (!started) return EVLINK_OK;
    slot->next = EVLINK_FIRST_RECORD;
    slot->ready = false;
    evlink_note_unread(slot, links->noted_end);
    return EVLINK_OK;
}

evlink_rc evlink_history_start(evlink *links) {
    uint16_t target;
    for (target = 0; target < evlink_system_total(links); target++) {
        evlink_rc result;
        if (!links->targets[target].known || marked_target(links, target)) continue;
        result = start_target(links, target);
        if (result != EVLINK_OK) return result;
    }
    return EVLINK_OK;
}

void evlink_history_rewind(evlink *links) {
    uint16_t target;
    for (target = 0; target < evlink_system_total(links); target++) {
        evlink_target *slot = &links->targets[target];
        if (!slot->known || slot->listed_at >= slot->next || !marked_target(links, target)) continue;
        slot->next = slot->listed_at;
        slot->ready = false;
    }
}
