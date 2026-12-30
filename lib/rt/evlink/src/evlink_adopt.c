#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/rt/evlink/src/evlink_internal.h"

static void forget_targets(evlink *links) {
    uint16_t target;
    for (target = 0; target < EV_MAX_SYSTEMS; target++) links->targets[target].known = false;
}

static evlink_rc adopt_head(evlink_pass *pass) {
    evlink *links = pass->links;
    links->starts = pass->head.start;
    if (links->stepped_since_open) memcpy(links->prior, links->latest, sizeof links->prior);
    memset(links->latest, 0, sizeof links->latest);
    links->opened = true;
    links->stepped_since_open = false;
    links->opened_at = pass->record->offset;
    links->listed = pass->head.systems;
    if (links->args.replay) {
        links->route_count = 0;
        return EVLINK_OK;
    }
    forget_targets(links);
    evlink_routes_forget(links);
    evlink_ahead_forget(links);
    return EVLINK_OK;
}

static void adopt_outlets(evlink *links, const evlink_listed *listed) {
    evlink_outlets *outlets = &links->latest[listed->index];
    uint16_t index;
    outlets->count = listed->outlets;
    for (index = 0; index < listed->outlets; index++) {
        outlets->kinds[index] = core_load_le16(listed->outlet_bytes + (uint32_t)index * EVLINK_OUTLET_BYTES);
    }
}

static evlink_rc adopt_system(evlink_pass *pass, const evlink_listed *listed) {
    evlink *links = pass->links;
    evlink_target *target = &links->targets[listed->index];
    bool keep = links->args.replay && target->known && target->next > listed->position;
    if (listed->index >= evlink_system_total(links)) return evlink_future_adopt(links, listed);
    if (!keep) target->next = listed->position;
    target->listed_at = listed->position;
    target->known = true;
    target->ready = false;
    adopt_outlets(links, listed);
    return links->args.replay ? EVLINK_OK : evlink_ahead_adopt(links, listed);
}

static evlink_rc adopt_route(evlink_pass *pass, const evlink_route *route) {
    evlink *links = pass->links;
    if (!links->args.replay) return evlink_route_keep(links, route);
    if (links->route_count >= EV_MAX_ROUTES) return EVLINK_CORRUPT;
    links->routes[links->route_count] = *route;
    links->route_count++;
    return EVLINK_OK;
}

evlink_rc evlink_open_apply(evlink *links, const rawfile_record *record) {
    evlink_pass pass = {links, record, adopt_head, adopt_system, adopt_route, {0, 0, 0}, 0, 0, 0, 0, 0, 0, 0};
    evlink_rc result = evlink_open_check(links, record);
    if (result == EVLINK_OK) result = links->args.replay ? evlink_open_skips(links, record) : evlink_note_open(links, record);
    if (result != EVLINK_OK) return result;
    result = evlink_open_walk(&pass);
    if (result == EVLINK_OK && links->args.replay) evlink_history_rewind(links);
    return result;
}
