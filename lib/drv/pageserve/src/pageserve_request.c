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

__attribute__((noinline)) static uint16_t pageserve_token_status(pageserve *driver, pageserve_slot *slot, const webhead_fields *fields,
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

static bool pageserve_look_query(pageserve_slot *slot, webhead_bytes target) {
    size_t front = pageserve_path_part(target).len + 1u;
    webhead_bytes query = {.bytes = target.bytes + front, .len = target.len - front};
    return target.len > front && pageserve_query_read(query, &slot->target);
}

__attribute__((noinline)) static uint16_t pageserve_look_status(pageserve *driver, pageserve_slot *slot, webhead_bytes target, bool mark) {
    const pageserve_asks *asks = &driver->config.asks;
    pageserve_kind kind;
    if (!mark && !pageserve_look_query(slot, target)) return PAGESERVE_BAD_REQUEST;
    if (pageserve_viewing(slot)) {
        slot->target.trouble_count = 0;
        return slot->target.ahead ? PAGESERVE_TOO_MANY : 0;
    }
    slot->person = asks->ops->person(asks->context, (core_str_t){.ptr = slot->email, .len = slot->email_len});
    if (mark && slot->person.standing != PAGESERVE_KNOWN) return PAGESERVE_FORBIDDEN;
    kind = slot->target.ahead ? PAGESERVE_KIND_AHEAD : PAGESERVE_KIND_LOOK;
    if (mark) kind = PAGESERVE_KIND_RECEIPT;
    return pageserve_rate_take(&driver->counters, slot->person.number, kind, pageserve_now(driver)) ? 0 : PAGESERVE_TOO_MANY;
}

static uint16_t pageserve_route_status(const pageserve_slot *slot, const webhead_fields *fields, const pageserve_place *place) {
    if (place->route == PAGESERVE_ROUTE_NONE) return PAGESERVE_NOT_FOUND;
    if (place->route == PAGESERVE_ROUTE_BAD) return PAGESERVE_BAD_REQUEST;
    if (place->route == PAGESERVE_ROUTE_RECEIPT) return pageserve_receipt_head(slot, fields);
    if (!webhead_equal(fields->method, core_str_from_cstr(PAGESERVE_READING))) return PAGESERVE_METHOD;
    return fields->field[WEBHEAD_FIELD_LENGTH].count == 0 ? 0 : PAGESERVE_BAD_REQUEST;
}

typedef struct pageserve_head_out {
    pageserve_place place;
    size_t head_bytes;
    size_t body_len;
    uint16_t status;
    uint8_t reserved[6];
} pageserve_head_out;

static uint16_t pageserve_page_status(pageserve *driver, pageserve_slot *slot, const webhead_fields *fields, pageserve_route route) {
    bool mark = route == PAGESERVE_ROUTE_MARK || route == PAGESERVE_ROUTE_RECEIPT;
    uint16_t status;
    if (!mark && route != PAGESERVE_ROUTE_LOOK) return 0;
    status = pageserve_look_status(driver, slot, fields->target, mark);
    if (status == 0 && !pageserve_viewing(slot) && route != PAGESERVE_ROUTE_MARK && !slot->target.ahead) pageserve_felt_keep(driver, slot, fields);
    return status;
}

static uint16_t pageserve_head_after_signin(pageserve *driver, pageserve_slot *slot, const webhead_fields *fields,
                                            pageserve_head_out *out) {
    uint16_t status;
    pageserve_tally_roll(driver, slot->now_utc);
    if (out->place.route == PAGESERVE_ROUTE_PRESS) {
        return pageserve_viewing(slot) ? pageserve_viewer_status(driver, slot, out->place.route, 0)
                                       : pageserve_press_status(driver, slot, fields, &out->body_len);
    }
    status = pageserve_route_status(slot, fields, &out->place);
    if (status == 0) status = pageserve_page_status(driver, slot, fields, out->place.route);
    if (pageserve_viewing(slot)) return pageserve_viewer_status(driver, slot, out->place.route, status);
    if (status != 0 && out->place.route == PAGESERVE_ROUTE_LOOK && !slot->target.ahead) pageserve_tally_refused(driver, status);
    return status;
}

static uint16_t pageserve_head_status(pageserve *driver, pageserve_slot *slot, pageserve_head_out *out) {
    webhead_fields fields;
    uint16_t status = webhead_scan(slot->head, out->head_bytes, &fields);
    if (status != 0) return status;
    status = webhead_single_check(&fields, webhead_equal(fields.method, core_str_from_cstr(PAGESERVE_READING)));
    if (status != 0) return status;
    out->place = pageserve_place_of(driver, fields.target);
    status = pageserve_token_status(driver, slot, &fields, &out->place);
    if (status != 0) return status;
    return pageserve_head_after_signin(driver, slot, &fields, out);
}

static void pageserve_answer_place(pageserve *driver, uint32_t index, const pageserve_place *place) {
    if (place->route == PAGESERVE_ROUTE_LOOK) {
        pageserve_look_enter(driver, index);
    } else if (place->route == PAGESERVE_ROUTE_MARK) {
        pageserve_answer_mark(driver, index);
    } else if (place->route == PAGESERVE_ROUTE_RECEIPT) {
        pageserve_answer_receipt(driver, index);
    } else {
        pageserve_answer(driver, index, place);
    }
}

static void pageserve_head_dispatch(pageserve *driver, uint32_t index, const pageserve_head_out *out) {
    pageserve_slot *slot = &driver->slots[index];
    slot->number = pageserve_number_told(slot, out->place.route);
    if (out->status != PAGESERVE_TOO_MANY && slot->person.standing == PAGESERVE_KNOWN) {
        pageserve_given_add(&driver->given, slot->number, slot->person.number);
    }
    if ((out->place.route == PAGESERVE_ROUTE_PRESS || out->place.route == PAGESERVE_ROUTE_RECEIPT) && out->status != 0) {
        pageserve_refuse_press(driver, index, out->status);
    } else if (out->place.route == PAGESERVE_ROUTE_PRESS && slot->head_len - out->head_bytes > out->body_len) {
        pageserve_refuse_press(driver, index, PAGESERVE_BAD_REQUEST);
    } else if (out->place.route == PAGESERVE_ROUTE_PRESS) {
        pageserve_press_enter(driver, index, out->head_bytes, out->body_len);
    } else if (out->status != 0) {
        pageserve_refuse(driver, index, out->status);
    } else {
        pageserve_answer_place(driver, index, &out->place);
    }
}

static bool pageserve_head_done(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    pageserve_head_out out = {.place = {.route = PAGESERVE_ROUTE_NONE, .kept = false, .file = NULL},
                              .head_bytes = 0,
                              .body_len = 0,
                              .status = PAGESERVE_HEAD_TOO_LARGE};
    webhead_end_rc end = webhead_end(slot->head, slot->head_len, &out.head_bytes);
    if (end == WEBHEAD_END_MORE) return false;
    slot->number = plis_number(driver->config.listener, index);
    if (end == WEBHEAD_END_FOUND) out.status = pageserve_head_status(driver, slot, &out);
    pageserve_head_dispatch(driver, index, &out);
    return true;
}

void pageserve_read_head(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    while (slot->phase == PAGESERVE_HEAD) {
        size_t got = 0;
        size_t room = sizeof slot->head - slot->head_len;
        plis_rc_t received = plis_recv(driver->config.listener, index, (plis_room_t){slot->head + slot->head_len, room}, &got);
        if (received == PLIS_AGAIN) return;
        if (received != PLIS_OK || got == 0 || got > room) {
            pageserve_close(driver, index);
            return;
        }
        slot->head_len += got;
        if (pageserve_head_done(driver, index)) return;
    }
}
