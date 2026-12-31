#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/keyserve/src/keyserve_internal.h"

static const char KEYSERVE_READING[] = "GET";
static const char KEYSERVE_VALUE_TYPE[] = "text/plain";

__attribute__((noinline)) static uint16_t keyserve_person_status(keyserve *driver, keyserve_slot *slot, const webhead_fields *fields) {
    const keyserve_signin *signin = &driver->config.signin;
    webhead_signer signer = {.site = &signin->site, .keys = signin->keys(signin->context), .scratch = driver->work.scratch,
                             .scratch_cap = sizeof driver->work.scratch, .result = &driver->work.result};
    webhead_asked asked = {.reading = webhead_equal(fields->method, core_str_from_cstr(KEYSERVE_READING)),
                           .page_itself = keyserve_address_read(fields->target).route == KEYSERVE_ROUTE_PAGE,
                           .site_optional = false};
    webhead_person person = {.email = slot->email, .email_cap = sizeof slot->email, .email_len = 0};
    uint16_t status;
    if (!keyserve_wall(driver, &signer.now_utc)) return KEYSERVE_UNAVAILABLE;
    status = webhead_person_check(fields, &signer, &asked, &person);
    keyserve_wipe(&driver->work, sizeof driver->work);
    if (status != 0) return status;
    slot->email_len = person.email_len;
    const keyserve_asks *asks = &driver->config.asks;
    slot->person = asks->ops->owner(asks->context, (core_str_t){.ptr = slot->email, .len = slot->email_len});
    return slot->person == 0 ? KEYSERVE_FORBIDDEN : 0;
}

static uint16_t keyserve_value_status(keyserve_slot *slot, const webhead_fields *fields) {
    const webhead_field *type = &fields->field[WEBHEAD_FIELD_TYPE];
    bool sets = slot->address.route == KEYSERVE_ROUTE_SET;
    uint16_t status;
    if (fields->field[WEBHEAD_FIELD_LENGTH].count == 0) return KEYSERVE_LENGTH_REQUIRED;
    status = webhead_length_check(fields, sets ? KEYSERVE_BODY_BYTES : 0, !sets, &slot->body_len);
    if (status != 0) return status;
    if (type->count != 1 || !webhead_equal_folded(type->value, core_str_from_cstr(KEYSERVE_VALUE_TYPE))) return KEYSERVE_MEDIA_TYPE;
    return 0;
}

static uint16_t keyserve_change_status(keyserve *driver, keyserve_slot *slot, const webhead_fields *fields) {
    uint16_t status;
    if (keyserve_rule(driver, slot->address.number) == NULL) return KEYSERVE_NOT_FOUND;
    status = keyserve_value_status(slot, fields);
    if (status != 0) return status;
    if (!keyserve_rate_allows(driver, slot->person)) return KEYSERVE_TOO_MANY;
    if (!keyserve_ready(driver)) return KEYSERVE_UNAVAILABLE;
    return keyserve_same_change(driver, &slot->address);
}

static uint16_t keyserve_route_status(keyserve *driver, keyserve_slot *slot, const webhead_fields *fields) {
    slot->address = keyserve_address_read(fields->target);
    if (slot->address.route == KEYSERVE_ROUTE_NONE) return KEYSERVE_NOT_FOUND;
    if (!webhead_equal(fields->method, core_str_from_cstr(keyserve_method_of(slot->address.route)))) return KEYSERVE_METHOD;
    if (keyserve_changes_a_key(slot->address.route)) return keyserve_change_status(driver, slot, fields);
    return fields->field[WEBHEAD_FIELD_LENGTH].count == 0 ? 0 : KEYSERVE_BAD_REQUEST;
}

static uint16_t keyserve_head_status(keyserve *driver, keyserve_slot *slot, size_t head_bytes) {
    webhead_fields fields;
    uint16_t status = webhead_scan(slot->head, head_bytes, &fields);
    bool reading;
    if (status != 0) return status;
    reading = webhead_equal(fields.method, core_str_from_cstr(KEYSERVE_READING));
    status = webhead_single_check(&fields, reading);
    if (status == 0) status = keyserve_person_status(driver, slot, &fields);
    if (status == 0) status = keyserve_route_status(driver, slot, &fields);
    if (status != 0 && status != KEYSERVE_TOO_MANY && !reading && slot->person != 0) keyserve_rate_refused(driver, slot->person);
    return status;
}

static bool keyserve_head_done(keyserve *driver, uint32_t index) {
    keyserve_slot *slot = &driver->slots[index];
    size_t head_bytes = 0;
    webhead_end_rc end = webhead_end(slot->head, slot->head_len, &head_bytes);
    uint16_t status = KEYSERVE_HEAD_TOO_LARGE;
    if (end == WEBHEAD_END_MORE) return false;
    if (end == WEBHEAD_END_FOUND) status = keyserve_head_status(driver, slot, head_bytes);
    if (status != 0) {
        keyserve_refuse(driver, index, status);
    } else if (keyserve_changes_a_key(slot->address.route)) {
        keyserve_begin_body(driver, index, head_bytes);
    } else {
        keyserve_answer(driver, index);
    }
    return true;
}

void keyserve_read_head(keyserve *driver, uint32_t index) {
    keyserve_slot *slot = &driver->slots[index];
    while (slot->phase == KEYSERVE_HEAD) {
        size_t got = 0;
        size_t room = sizeof slot->head - slot->head_len;
        plis_rc_t received = plis_recv(driver->config.listener, index, (plis_room_t){slot->head + slot->head_len, room}, &got);
        if (received == PLIS_AGAIN) return;
        if (received != PLIS_OK || got == 0 || got > room) {
            keyserve_close(driver, index);
            return;
        }
        slot->head_len += got;
        if (keyserve_head_done(driver, index)) return;
    }
}
