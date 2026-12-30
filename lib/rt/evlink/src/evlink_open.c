#include "lib/rt/evlink/src/evlink_internal.h"

static evlink_rc read_head(evlink_reader *reader, evlink_open_head *head) {
    head->systems = evlink_read16(reader);
    head->routes = evlink_read16(reader);
    evlink_read_zero(reader, EVLINK_HEAD_ZERO_BYTES);
    head->start = evlink_read64(reader);
    if (reader->broken || head->systems > EV_MAX_SYSTEMS || head->routes > EV_MAX_ROUTES) return EVLINK_CORRUPT;
    return EVLINK_OK;
}

evlink_rc evlink_read_system(evlink_reader *reader, evlink_listed *listed) {
    uint32_t outlet_bytes;
    listed->name = evlink_read_bytes(reader, EVLINK_NAME_BYTES);
    listed->position = evlink_read64(reader);
    listed->catalogs = evlink_read16(reader);
    listed->outlets = evlink_read16(reader);
    evlink_read_zero(reader, EVLINK_SYSTEM_ZERO_BYTES);
    if (reader->broken || listed->catalogs > EV_SCOPE_COUNT || listed->outlets > EV_MAX_OUTLETS) return EVLINK_CORRUPT;
    outlet_bytes = (uint32_t)listed->outlets * EVLINK_OUTLET_BYTES;
    listed->record_bytes = evlink_system_record_bytes(listed->catalogs, listed->outlets);
    listed->catalog_bytes = evlink_read_bytes(reader, (uint32_t)listed->catalogs * EVLINK_CATALOG_BYTES);
    listed->outlet_bytes = evlink_read_bytes(reader, outlet_bytes);
    evlink_read_zero(reader, core_at_most_u32(evlink_round8(outlet_bytes) - outlet_bytes, UINT32_MAX));
    return reader->broken ? EVLINK_CORRUPT : EVLINK_OK;
}

static uint16_t minus_one(uint16_t value) { value--; return value; }

evlink_rc evlink_read_route(evlink_reader *reader, uint16_t systems, evlink_route *route) {
    uint16_t from = evlink_read16(reader);
    uint16_t into;
    route->from_kind = evlink_read16(reader);
    into = evlink_read16(reader);
    route->into_kind = evlink_read16(reader);
    route->since = evlink_read64(reader);
    route->known = true;
    route->carried = false;
    if (reader->broken || from == 0 || into == 0 || from > systems || into > systems || from == into) {
        return EVLINK_CORRUPT;
    }
    route->from = minus_one(from);
    route->into = minus_one(into);
    return EVLINK_OK;
}

static evlink_rc walk_systems(evlink_pass *pass, evlink_reader *reader) {
    evlink_listed listed;
    evlink_rc result = EVLINK_OK;
    uint16_t index;
    for (index = 0; result == EVLINK_OK && index < pass->head.systems; index++) {
        listed.index = index;
        result = evlink_read_system(reader, &listed);
        if (result == EVLINK_OK && pass->system_rule != NULL) result = pass->system_rule(pass, &listed);
    }
    return result;
}

static evlink_rc walk_routes(evlink_pass *pass, evlink_reader *reader) {
    evlink_route route;
    evlink_rc result = EVLINK_OK;
    uint16_t index;
    for (index = 0; result == EVLINK_OK && index < pass->head.routes; index++) {
        pass->route_index = index;
        result = evlink_read_route(reader, pass->head.systems, &route);
        if (result == EVLINK_OK && pass->route_rule != NULL) result = pass->route_rule(pass, &route);
    }
    return result;
}

evlink_rc evlink_open_walk(evlink_pass *pass) {
    evlink_reader reader = evlink_reader_of(pass->record->body, pass->record->body_bytes);
    evlink_rc result = read_head(&reader, &pass->head);
    if (result == EVLINK_OK && pass->head_rule != NULL) result = pass->head_rule(pass);
    if (result == EVLINK_OK) result = walk_systems(pass, &reader);
    if (result == EVLINK_OK) result = walk_routes(pass, &reader);
    if (result == EVLINK_OK && !evlink_read_done(&reader)) result = EVLINK_CORRUPT;
    return result;
}

static bool offset_fits(const evlink_pass *pass, uint64_t offset) {
    if (offset % EVLINK_ALIGN != 0) return false;
    return offset >= evlink_floor(pass->links) && offset <= pass->record->group;
}

static bool fits_or_low(const evlink_pass *pass, uint64_t offset, uint16_t target, uint32_t *low) {
    if (offset >= evlink_floor(pass->links) || target >= EV_MAX_SYSTEMS) return offset_fits(pass, offset);
    *low |= 1u << target;
    return offset >= EVLINK_FIRST_RECORD && offset % EVLINK_ALIGN == 0;
}

static uint16_t listed_before(const evlink *links) {
    uint16_t count = 0;
    uint16_t target;
    for (target = 0; target < EV_MAX_SYSTEMS; target++) {
        if (links->targets[target].known) count++;
    }
    return count;
}

static evlink_rc check_head(evlink_pass *pass) {
    bool longer = pass->head.systems > evlink_system_total(pass->links);
    if ((longer && pass->links->args.replay) || pass->head.systems < pass->previous) return EVLINK_SYSTEMS;
    return pass->head.start == pass->links->starts + 1u ? EVLINK_OK : EVLINK_CORRUPT;
}

static evlink_rc check_identity(const evlink_pass *pass, const evlink_listed *listed, const ev_system *system) {
    if (listed->index < evlink_system_total(pass->links)) {
        return system == NULL ? EVLINK_SYSTEMS : evlink_check_name(system, listed->name);
    }
    if (pass->links->args.replay) return EVLINK_SYSTEMS;
    return listed->name[EVLINK_NAME_BYTES - 1u] == 0 ? EVLINK_OK : EVLINK_CORRUPT;
}

static evlink_rc check_system(evlink_pass *pass, const evlink_listed *listed) {
    const ev_system *system = evlink_system_decl(pass->links, listed->index);
    evlink_rc result = check_identity(pass, listed, system);
    if (result == EVLINK_OK && !fits_or_low(pass, listed->position, listed->index, &pass->low)) result = EVLINK_CORRUPT;
    if (result == EVLINK_OK) result = evlink_check_catalogs(pass, system, listed);
    return result;
}

static evlink_rc check_route(evlink_pass *pass, const evlink_route *route) {
    bool marker = evlink_is_marker(route) && route->into < EV_MAX_SYSTEMS;
    if (marker) pass->marked |= 1u << route->into;
    if (marker && route->since > EVLINK_FIRST_RECORD) pass->open |= 1u << route->into;
    return fits_or_low(pass, route->since, route->into, &pass->low_since) ? EVLINK_OK : EVLINK_CORRUPT;
}

evlink_rc evlink_open_check(evlink *links, const rawfile_record *record) {
    evlink_pass pass = {links, record, check_head, check_system, check_route, {0, 0, 0}, listed_before(links), 0, 0, 0, 0, 0, 0};
    evlink_rc result = evlink_open_walk(&pass);
    if (result == EVLINK_OK && ((pass.low & ~pass.open) | (pass.low_since & ~pass.marked)) != 0) return EVLINK_CORRUPT;
    return result;
}

static evlink_rc skip_system(evlink_pass *pass, const evlink_listed *listed) {
    const evlink_target *target = &pass->links->targets[listed->index];
    if (!target->known || listed->position <= target->next) return EVLINK_OK;
    return evlink_model_skips(pass->links, listed->index, listed->position);
}

evlink_rc evlink_open_skips(evlink *links, const rawfile_record *record) {
    evlink_pass pass = {links, record, NULL, skip_system, NULL, {0, 0, 0}, 0, 0, 0, 0, 0, 0, 0};
    return evlink_open_walk(&pass);
}
