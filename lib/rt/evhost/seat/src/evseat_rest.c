#include "lib/rt/evhost/seat/src/evseat_internal.h"

static evseat_rc seat_routes(evseat *seat, evseat_report *report) {
    ev_route *routes = seat->room.tables;
    uint32_t count = (uint32_t)seat->application.route_count + seat->application.retired_count;
    for (uint32_t index = 0; index < count; index++) {
        const ev_entry *entry = evgraft_entry_known(seat->apps, seat->seated + 1, routes[index].entry);
        if (entry == NULL) return evseat_fail(report, EVSEAT_ROUTE, routes[index].from);
        routes[index].entry = entry;
    }
    return EVSEAT_OK;
}

static evseat_rc plan_fits(const evseat *seat, evseat_report *report) {
    const evplan_tables *plan = &seat->room.plan;
    evplan_counts counts;
    evseat_rc result;
    if (!evplan_need(&seat->application, &counts)) return evseat_fail(report, EVSEAT_NOT_WHOLE, EVGRAFT_NONE);
    result = evseat_fits(report, EVSEAT_PLAN, (evseat_size){.needed = counts.kinds, .room = plan->kind_cap});
    if (result == EVSEAT_OK) {
        result = evseat_fits(report, EVSEAT_PLAN, (evseat_size){.needed = counts.refs, .room = plan->ref_cap});
    }
    if (result == EVSEAT_OK) {
        result = evseat_fits(report, EVSEAT_PLAN, (evseat_size){.needed = counts.instances, .room = plan->instance_cap});
    }
    return result;
}

static void take_room(evseat *seat) {
    evhost_config *hosting = &seat->hosting;
    *hosting = *seat->foreign;
    hosting->application = &seat->application;
    hosting->tables = seat->room.plan;
    hosting->memory = seat->room.memory;
    hosting->scratch = seat->room.scratch;
    hosting->head_rows = seat->foreign->head_cap > 0 ? seat->room.heads : NULL;
}

static evseat_rc host_fits(evseat *seat, evseat_report *report) {
    const evseat_room *room = &seat->room;
    evhost_config *hosting = &seat->hosting;
    size_t needed;
    evseat_rc result;
    hosting->reserve_bytes = evhost_drain_bytes(hosting);
    hosting->refusal_limit = 1;
    needed = evhost_memory_bytes(hosting);
    hosting->reserve_bytes = seat->foreign->reserve_bytes;
    hosting->refusal_limit = seat->foreign->refusal_limit;
    if (needed == 0) return evseat_fail(report, EVSEAT_NOT_WHOLE, EVGRAFT_NONE);
    result = evseat_fits(report, EVSEAT_HOST, (evseat_size){.needed = needed, .room = room->memory.size});
    if (result == EVSEAT_OK) {
        result = evseat_fits(report, EVSEAT_SCRATCH, (evseat_size){.needed = hosting->scratch_bytes, .room = room->scratch_bytes});
    }
    if (result == EVSEAT_OK) {
        result = evseat_fits(report, EVSEAT_HEADS, (evseat_size){.needed = hosting->head_cap, .room = room->head_cap});
    }
    return result;
}

evseat_rc evseat_rest(evseat *seat, evseat_report *report) {
    evseat_rc result = seat_routes(seat, report);
    if (result == EVSEAT_OK) result = plan_fits(seat, report);
    if (result != EVSEAT_OK) return result;
    take_room(seat);
    result = host_fits(seat, report);
    seat->done = result == EVSEAT_OK;
    return result;
}
