#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/pageserve/src/pageserve_internal.h"

static const bool PAGESERVE_VIEWER_OPENS[PAGESERVE_ROUTES] = {[PAGESERVE_ROUTE_SHELL] = true,
                                                              [PAGESERVE_ROUTE_SIGNED_IN] = true,
                                                              [PAGESERVE_ROUTE_FILE] = true,
                                                              [PAGESERVE_ROUTE_LOOK] = true,
                                                              [PAGESERVE_ROUTE_MARK] = true};

bool pageserve_viewing(const pageserve_slot *slot) {
    return slot->person.standing == PAGESERVE_VIEWER;
}

static bool pageserve_viewer_room(const pageserve *driver, bool look) {
    uint32_t open = 0;
    for (uint32_t index = 0; index < PAGESERVE_CONNECTIONS; index++) {
        const pageserve_slot *slot = &driver->slots[index];
        if (!pageserve_viewing(slot)) continue;
        if (look && pageserve_looking(slot)) return false;
        open++;
    }
    return open <= PAGESERVE_VIEWER_CONNECTIONS;
}

static bool pageserve_viewer_take(const pageserve *driver, uint64_t *stamps, uint32_t most, uint32_t *next) {
    uint64_t now = pageserve_now(driver);
    uint64_t oldest = stamps[*next];
    if (oldest != 0 && now < pageserve_later(oldest - 1u, PAGESERVE_WINDOW_MS)) return false;
    stamps[*next] = pageserve_later(now, 1);
    *next = (*next + 1u) % most;
    return true;
}

static uint16_t pageserve_viewer_judge(pageserve *driver, pageserve_route route) {
    pageserve_viewer *viewer = &driver->viewer;
    bool look = route == PAGESERVE_ROUTE_LOOK;
    if (route >= PAGESERVE_ROUTES || !PAGESERVE_VIEWER_OPENS[route]) return PAGESERVE_FORBIDDEN;
    if (!pageserve_viewer_room(driver, look)) return PAGESERVE_TOO_MANY;
    if (!look) {
        return pageserve_viewer_take(driver, viewer->others, PAGESERVE_VIEWER_OTHERS, &viewer->other_next) ? 0 : PAGESERVE_TOO_MANY;
    }
    if (!pageserve_viewer_take(driver, viewer->looks, PAGESERVE_VIEWER_LOOKS, &viewer->look_next)) return PAGESERVE_TOO_MANY;
    pageserve_tally_viewer(driver);
    return 0;
}

uint16_t pageserve_viewer_status(pageserve *driver, pageserve_slot *slot, pageserve_route route, uint16_t status) {
    uint16_t judged = status == 0 ? pageserve_viewer_judge(driver, route) : status;
    slot->signed_in = judged == 0;
    return judged;
}
