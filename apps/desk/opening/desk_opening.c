#include <string.h>

#include "apps/desk/maps/desk_maps.h"
#include "apps/desk/opening/desk_opening.h"

static const uint16_t desk_opening_keys[] = {GUEST_KEY_SHIFT, GUEST_KEY_CTRL, GUEST_KEY_ALT, GUEST_KEY_ALT_RIGHT, GUEST_KEY_HOME};

static void desk_opening_mark_all(desk_opening *opening, desk_app_keys *keys, const work_page_release_wanted *wanted) {
    for (uint32_t idx = 0u; idx < sizeof desk_opening_keys / sizeof desk_opening_keys[0]; idx++) {
        uint16_t mapped = 0u;
        if (desk_app_map_key(desk_opening_keys[idx], &mapped)) {
            desk_app_keys_set(keys, mapped, true);
        }
    }
    opening->button_down = 1u;
    opening->release_num = wanted->request_num;
    opening->release_run = wanted->run_id;
    opening->release_wanted = 1u;
}

bool desk_opening_note(desk_opening *opening, desk_app_keys *keys, uint16_t kind, ev_bytes payload) {
    if (kind == WORK_PAGE_RELEASE_WANTED && payload.len == sizeof(work_page_release_wanted)) {
        work_page_release_wanted wanted;
        memcpy(&wanted, payload.bytes, sizeof wanted);
        desk_opening_mark_all(opening, keys, &wanted);
        return true;
    }
    if (kind == WORK_PAGE_LINK_WANTED && payload.len == sizeof opening->link) {
        memcpy(&opening->link, payload.bytes, sizeof opening->link);
        opening->link_wanted = 1u;
    }
    return false;
}

bool desk_opening_released(const desk_opening *opening, const desk_app_keys *keys, work_page_released *released) {
    if (opening->release_wanted == 0u || opening->button_down != 0u || desk_app_keys_any(keys)) {
        return false;
    }
    *released = (work_page_released){.request_num = opening->release_num, .run_id = opening->release_run};
    return true;
}

static uint8_t desk_opening_answer(desk_link_answer answer) {
    switch (answer) {
    case DESK_LINK_WRITTEN:
        return WORK_PAGE_LINK_GOOD;
    case DESK_LINK_OTHER_PLAN:
        return WORK_PAGE_LINK_OTHER_PLAN;
    case DESK_LINK_HOST_NOT_LISTED:
        return WORK_PAGE_LINK_HOST_NOT_LISTED;
    default:
        return WORK_PAGE_LINK_CANNOT_WRITE;
    }
}

bool desk_opening_link(desk_opening *opening, const desk_opening_port *port, const desk_pages_plan *loaded, work_page_link_written *written) {
    desk_link_pair pair;
    if (opening->link_wanted == 0u) {
        return false;
    }
    opening->link_wanted = 0u;
    *written = (work_page_link_written){
        .request_num = opening->link.request_num, .run_id = opening->link.run_id, .answer = WORK_PAGE_LINK_CANNOT_WRITE};
    memcpy(pair.plan_hash, opening->link.plan_hash, sizeof pair.plan_hash);
    memcpy(pair.site_hash, opening->link.site_hash, sizeof pair.site_hash);
    if (port->write != NULL) {
        written->answer = desk_opening_answer(port->write(port->context, loaded, &pair));
    }
    return true;
}
