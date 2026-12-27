#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/pageserve/src/pageserve_internal.h"

bool pageserve_presses_on(const pageserve_presses *presses) {
    return presses->begin != NULL && presses->step != NULL && presses->drop != NULL;
}

bool pageserve_presses_sound(const pageserve_presses *presses) {
    bool any = presses->context != NULL || presses->begin != NULL || presses->step != NULL || presses->drop != NULL;
    return !any || pageserve_presses_on(presses);
}

static uint32_t pageserve_press_free_room(const pageserve *driver) {
    for (uint32_t index = 0; index < PAGESERVE_PRESS_PLACES; index++) {
        if (!driver->press_rooms[index].used) return index;
    }
    return PAGESERVE_PRESS_PLACES;
}

uint16_t pageserve_press_status(pageserve *driver, pageserve_slot *slot, const webhead_fields *fields, size_t *body_len) {
    const pageserve_asks *asks = &driver->config.asks;
    uint16_t status;
    slot->person = asks->person(asks->context, (core_str_t){.ptr = slot->email, .len = slot->email_len});
    if (slot->person.standing != PAGESERVE_KNOWN) return PAGESERVE_FORBIDDEN;
    if (!pageserve_rate_take(driver, slot->person.number, PAGESERVE_KIND_CHANGE)) return PAGESERVE_TOO_MANY;
    status = webhead_write_check(fields, driver->config.signin.site.origin, PAGESERVE_PRESS_BODY_MAX, body_len);
    if (status != 0) return status;
    return pageserve_press_free_room(driver) < PAGESERVE_PRESS_PLACES ? 0 : PAGESERVE_PRESS_FULL;
}

static void pageserve_press_open(pageserve *driver, uint32_t index, uint32_t place, size_t head_bytes) {
    pageserve_slot *slot = &driver->slots[index];
    pageserve_press_room *room = &driver->press_rooms[place];
    size_t early = slot->head_len - head_bytes;
    room->used = true;
    room->body_got = early;
    if (early > 0) memcpy(room->body, slot->head + head_bytes, early);
    pageserve_wipe(slot->head, sizeof slot->head);
    slot->press = true;
    slot->place = place;
    slot->phase = PAGESERVE_PRESS_BODY;
    slot->deadline_ms = pageserve_later(pageserve_now(driver), PAGESERVE_HEAD_MS);
}

void pageserve_press_enter(pageserve *driver, uint32_t index, size_t head_bytes, size_t body_len) {
    uint32_t place = pageserve_press_free_room(driver);
    if (place >= PAGESERVE_PRESS_PLACES) {
        pageserve_refuse_press(driver, index, PAGESERVE_PRESS_FULL);
        return;
    }
    driver->press_rooms[place].body_len = body_len;
    pageserve_press_open(driver, index, place, head_bytes);
    pageserve_read_body(driver, index);
}

static bool pageserve_press_no_extra(pageserve *driver, uint32_t index) {
    unsigned char extra = 0;
    size_t got = 0;
    plis_rc_t more = plis_recv(driver->config.listener, index, &extra, 1, &got);
    extra = 0;
    if (more == PLIS_OK && got > 0) {
        pageserve_refuse_press(driver, index, PAGESERVE_BAD_REQUEST);
        return false;
    }
    if (more != PLIS_AGAIN && more != PLIS_OK) {
        pageserve_close(driver, index);
        return false;
    }
    return true;
}

static void pageserve_press_finish_body(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    pageserve_press_room *room = &driver->press_rooms[slot->place];
    bool ok_body;
    if (!pageserve_press_no_extra(driver, index)) return;
    ok_body = pressbody_parse(room->body, room->body_len, &room->parsed);
    pageserve_wipe(room->body, room->body_len);
    if (!ok_body) {
        pageserve_refuse_press(driver, index, PAGESERVE_BAD_REQUEST);
        return;
    }
    if (!core_buf_init(&slot->lines, slot->text, sizeof slot->text)) {
        pageserve_close(driver, index);
        return;
    }
    driver->looks++;
    slot->order = driver->looks;
    slot->phase = PAGESERVE_WAITING;
    slot->deadline_ms = pageserve_later(pageserve_now(driver), PAGESERVE_WORK_MS);
}

void pageserve_read_body(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    pageserve_press_room *room = &driver->press_rooms[slot->place];
    while (slot->phase == PAGESERVE_PRESS_BODY && room->body_got < room->body_len) {
        size_t got = 0;
        size_t left = room->body_len - room->body_got;
        plis_rc_t received = plis_recv(driver->config.listener, index, room->body + room->body_got, left, &got);
        if (received == PLIS_AGAIN) return;
        if (received != PLIS_OK || got == 0 || got > left) {
            pageserve_close(driver, index);
            return;
        }
        room->body_got += got;
    }
    if (slot->phase == PAGESERVE_PRESS_BODY) pageserve_press_finish_body(driver, index);
}

static pressbody_form pageserve_press_form_of(uint8_t value) {
    if (value == PRESSBODY_TAP) return PRESSBODY_TAP;
    if (value == PRESSBODY_YES) return PRESSBODY_YES;
    if (value == PRESSBODY_NO) return PRESSBODY_NO;
    if (value == PRESSBODY_NEXT) return PRESSBODY_NEXT;
    return PRESSBODY_NONE;
}

static bool pageserve_press_begin(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    const pressbody *parsed = &driver->press_rooms[slot->place].parsed;
    pageserve_press press = {.tap = {.ptr = parsed->tap, .len = parsed->tap_len},
                             .thing = {.ptr = parsed->thing, .len = parsed->thing_len},
                             .seen = {.ptr = parsed->seen, .len = parsed->seen_len},
                             .email = {.ptr = slot->email, .len = slot->email_len},
                             .now_utc = slot->now_utc,
                             .starts = driver->starts,
                             .counter = slot->order,
                             .person = slot->person,
                             .form = pageserve_press_form_of(parsed->form)};
    memcpy(press.number, parsed->number, sizeof press.number);
    pageserve_tally_press(driver);
    if (!driver->config.presses.begin(driver->config.presses.context, &press)) return false;
    slot->phase = PAGESERVE_WORKING;
    return true;
}

void pageserve_press_free(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    if (slot->press && slot->place < PAGESERVE_PRESS_PLACES) {
        pageserve_wipe(&driver->press_rooms[slot->place], sizeof driver->press_rooms[slot->place]);
    }
    slot->press = false;
}

void pageserve_press_late(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    bool working = slot->phase == PAGESERVE_WORKING;
    slot->phase = PAGESERVE_WAITING;
    pageserve_press_unknown(driver, index);
    if (working) driver->config.presses.drop(driver->config.presses.context);
}

static void pageserve_press_step(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    pageserve_step step = driver->config.presses.step(driver->config.presses.context, &slot->lines);
    bool sound = !core_buf_overflow(&slot->lines);
    if (step == PAGESERVE_MORE || step == PAGESERVE_WAITS) {
        slot->again_ms = step == PAGESERVE_WAITS ? pageserve_later(pageserve_now(driver), PAGESERVE_AGAIN_MS) : 0;
        if (!sound) pageserve_press_late(driver, index);
        return;
    }
    if (step == PAGESERVE_DONE && sound && core_buf_len(&slot->lines) > 0) {
        pageserve_answer_press(driver, index);
    } else {
        pageserve_press_unknown(driver, index);
    }
}

void pageserve_press_work(pageserve *driver, uint32_t index) {
    if (driver->slots[index].phase == PAGESERVE_WAITING && !pageserve_press_begin(driver, index)) {
        pageserve_press_unknown(driver, index);
    } else {
        pageserve_press_step(driver, index);
    }
    if (driver->slots[index].phase == PAGESERVE_SENDING) pageserve_send(driver, index);
}
