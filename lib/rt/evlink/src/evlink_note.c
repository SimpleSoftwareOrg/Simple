#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/rt/evlink/src/evlink_internal.h"

enum { TAKER_SPREAD = 31 };

static uint32_t taker_row(uint16_t system, uint16_t kind) {
    return ((uint32_t)system * TAKER_SPREAD + kind) % EVLINK_TAKER_ROWS;
}

void evlink_note_takers(evlink *links) {
    memset(links->takers, 0, sizeof links->takers);
    for (uint16_t index = 0; index < links->build_routes && index < EV_MAX_ROUTES; index++) {
        const evlink_route *route = &links->routes[index];
        uint16_t *first = &links->takers[taker_row(route->from, route->from_kind)];
        uint16_t slot = 0;
        if (!core_narrow_u16(index + 1u, &slot) || slot > EV_MAX_ROUTES) continue;
        links->takers_after[index] = *first;
        *first = slot;
    }
}

static void note_routed(evlink_target *slot, uint64_t offset) {
    if (slot->last < slot->next) slot->first = offset;
    slot->last = offset;
}

void evlink_note_unread(evlink_target *slot, uint64_t end) {
    bool any = end > EVLINK_FIRST_RECORD;
    slot->first = any ? EVLINK_FIRST_RECORD : 0;
    slot->last = any ? end - EVLINK_ALIGN : 0;
}

static bool may_take(const evlink *links, const evlink_route *route, uint64_t offset) {
    return route->since <= offset || evlink_in_history(links, route, offset);
}

static void note_refusal(evlink *links, const rawfile_record *record) {
    for (uint16_t target = 0; target < evlink_system_total(links); target++) {
        if (evlink_refusal_for(record, target)) note_routed(&links->targets[target], record->offset);
    }
}

void evlink_note_event(evlink *links, const rawfile_record *record) {
    uint16_t from = ev_system_place(record->system);
    uint16_t kind = record->head.kind;
    if (links->args.replay || record->system == 0 || from >= EV_MAX_SYSTEMS) return;
    if (kind == EV_KIND_STEP_REFUSED) note_refusal(links, record);
    for (uint16_t place = links->takers[taker_row(from, kind)]; place != 0; place = links->takers_after[place - 1u]) {
        const evlink_route *route = &links->routes[place - 1u];
        if (route->from_kind != kind || route->from != from || route->into >= EV_MAX_SYSTEMS) continue;
        if (may_take(links, route, record->offset)) note_routed(&links->targets[route->into], record->offset);
    }
}

static evlink_rc note_system(evlink_pass *pass, const evlink_listed *listed) {
    evlink_target *slot = &pass->links->targets[listed->index];
    if (listed->index >= evlink_system_total(pass->links)) return EVLINK_OK;
    if (!slot->known || listed->position < slot->next) evlink_note_unread(slot, pass->record->group);
    return EVLINK_OK;
}

static uint64_t since_before(const evlink_pass *pass, const evlink_route *stored) {
    const evlink *links = pass->links;
    uint16_t place = pass->route_index;
    if (place < links->build_routes && evlink_same_route(&links->routes[place], stored)) return links->routes[place].since;
    for (uint16_t index = 0; index < links->build_routes && index < EV_MAX_ROUTES; index++) {
        if (evlink_same_route(&links->routes[index], stored)) return links->routes[index].since;
    }
    return 0;
}

static evlink_rc note_route(evlink_pass *pass, const evlink_route *stored) {
    bool moved_back = stored->since < pass->record->group && stored->since < since_before(pass, stored);
    bool reaches_back = evlink_is_marker(stored) ? stored->since > EVLINK_FIRST_RECORD : moved_back;
    if (reaches_back && stored->into < evlink_system_total(pass->links)) evlink_note_unread(&pass->links->targets[stored->into], pass->record->group);
    return EVLINK_OK;
}

evlink_rc evlink_note_open(evlink *links, const rawfile_record *record) {
    evlink_pass pass = {.links = links, .record = record, .system_rule = note_system, .route_rule = note_route};
    return evlink_open_walk(&pass);
}

void evlink_note_seek(evlink *links) {
    for (uint16_t target = 0; target < evlink_system_total(links); target++) {
        evlink_target *slot = &links->targets[target];
        slot->seek = slot->last < slot->next ? links->noted_end : slot->first;
    }
}
