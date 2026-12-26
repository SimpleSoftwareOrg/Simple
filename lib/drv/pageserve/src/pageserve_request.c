#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/pageserve/src/pageserve_internal.h"

static const char PAGESERVE_READING[] = "GET";

static bool pageserve_keys_ready(const signin_store *keys) {
    if (keys == NULL || keys->store.n_keys == 0 || keys->age_known != 1) return false;
    return keys->age_s < EDGETOKEN_KEYS_MAX_AGE_S;
}

static bool pageserve_opened_by_hand(const pageserve_place *place) {
    return place->route == PAGESERVE_ROUTE_SHELL || place->route == PAGESERVE_ROUTE_SIGNED_IN;
}

static bool pageserve_host_ours(const webhead_fields *fields, core_str_t origin) {
    const webhead_field *host = &fields->field[WEBHEAD_FIELD_HOST];
    return host->count == 1 && webhead_equal_folded(host->value, pageserve_host_of(origin));
}

static uint16_t pageserve_token_status(pageserve *driver, pageserve_slot *slot, const webhead_fields *fields,
                                       const pageserve_place *place) {
    const pageserve_signin *signin = &driver->config.signin;
    webhead_signer signer = {.site = &signin->site, .keys = signin->keys(signin->context), .scratch = driver->work.scratch,
                             .scratch_cap = sizeof driver->work.scratch, .result = &driver->work.result};
    webhead_asked asked = {.reading = webhead_equal(fields->method, core_str_from_cstr(PAGESERVE_READING)),
                           .page_itself = pageserve_opened_by_hand(place),
                           .site_optional = false};
    webhead_person caller = {.email = slot->email, .email_cap = sizeof slot->email, .email_len = 0};
    uint16_t status;
    if (!evhost_is_open(driver->config.host) || !pageserve_keys_ready(signer.keys)) return PAGESERVE_UNAVAILABLE;
    if (!pageserve_wall(driver, &slot->now_utc)) return PAGESERVE_UNAVAILABLE;
    signer.now_utc = slot->now_utc;
    status = webhead_person_check(fields, &signer, &asked, &caller);
    if (status == 0 && !pageserve_host_ours(fields, signin->site.origin)) status = WEBHEAD_FORBIDDEN;
    slot->email_len = caller.email_len;
    slot->signed_in = status == 0;
    if (status == 0 && caller.viewer) slot->person.standing = PAGESERVE_VIEWER;
    return status;
}

static uint16_t pageserve_look_status(pageserve *driver, pageserve_slot *slot, webhead_bytes target) {
    const pageserve_asks *asks = &driver->config.asks;
    size_t front = pageserve_path_part(target).len + 1u;
    webhead_bytes query = {.bytes = target.bytes + front, .len = target.len - front};
    if (target.len <= front || !pageserve_target_read(query, &slot->target)) return PAGESERVE_BAD_REQUEST;
    if (pageserve_viewing(slot)) {
        slot->target.trouble_count = 0;
        return 0;
    }
    slot->person = asks->person(asks->context, (core_str_t){.ptr = slot->email, .len = slot->email_len});
    return pageserve_rate_take(driver, slot->person.number, PAGESERVE_KIND_LOOK) ? 0 : PAGESERVE_TOO_MANY;
}

static uint16_t pageserve_route_status(const webhead_fields *fields, const pageserve_place *place) {
    if (place->route == PAGESERVE_ROUTE_NONE) return PAGESERVE_NOT_FOUND;
    if (place->route == PAGESERVE_ROUTE_BAD) return PAGESERVE_BAD_REQUEST;
    if (!webhead_equal(fields->method, core_str_from_cstr(PAGESERVE_READING))) return PAGESERVE_METHOD;
    return fields->field[WEBHEAD_FIELD_LENGTH].count == 0 ? 0 : PAGESERVE_BAD_REQUEST;
}

static uint16_t pageserve_head_status(pageserve *driver, pageserve_slot *slot, size_t head_bytes, pageserve_place *place) {
    webhead_fields fields;
    uint16_t status = webhead_scan(slot->head, head_bytes, &fields);
    if (status != 0) return status;
    status = webhead_single_check(&fields, webhead_equal(fields.method, core_str_from_cstr(PAGESERVE_READING)));
    if (status != 0) return status;
    *place = pageserve_place_of(driver, fields.target);
    status = pageserve_token_status(driver, slot, &fields, place);
    if (status != 0) return status;
    pageserve_tally_roll(driver, slot->now_utc);
    status = pageserve_route_status(&fields, place);
    if (status == 0 && place->route == PAGESERVE_ROUTE_LOOK) status = pageserve_look_status(driver, slot, fields.target);
    if (pageserve_viewing(slot)) return pageserve_viewer_status(driver, slot, place->route, status);
    if (status != 0 && place->route == PAGESERVE_ROUTE_LOOK) pageserve_tally_refused(driver, status);
    return status;
}

static bool pageserve_head_done(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    pageserve_place place = {.route = PAGESERVE_ROUTE_NONE, .kept = false, .file = NULL};
    size_t head_bytes = 0;
    webhead_end_rc end = webhead_end(slot->head, slot->head_len, &head_bytes);
    uint16_t status = PAGESERVE_HEAD_TOO_LARGE;
    if (end == WEBHEAD_END_MORE) return false;
    if (end == WEBHEAD_END_FOUND) status = pageserve_head_status(driver, slot, head_bytes, &place);
    if (status != 0) {
        pageserve_refuse(driver, index, status);
    } else if (place.route == PAGESERVE_ROUTE_LOOK) {
        pageserve_look_enter(driver, index);
    } else {
        pageserve_answer(driver, index, &place);
    }
    return true;
}

void pageserve_read_head(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    while (slot->phase == PAGESERVE_HEAD) {
        size_t got = 0;
        size_t room = sizeof slot->head - slot->head_len;
        plis_rc_t received = plis_recv(driver->config.listener, index, slot->head + slot->head_len, room, &got);
        if (received == PLIS_AGAIN) return;
        if (received != PLIS_OK || got == 0 || got > room) {
            pageserve_close(driver, index);
            return;
        }
        slot->head_len += got;
        if (pageserve_head_done(driver, index)) return;
    }
}
