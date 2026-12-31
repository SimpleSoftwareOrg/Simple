#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/pageserve/src/pageserve_internal.h"

static const char PAGESERVE_WRITING[] = "POST";

bool pageserve_presses_on(const pageserve_presses *presses) {
    const pageserve_presses_ops *ops = presses->ops;
    return ops != NULL && ops->begin != NULL && ops->step != NULL && ops->drop != NULL;
}

bool pageserve_presses_sound(const pageserve_presses *presses) {
    bool any = presses->context != NULL || presses->ops != NULL;
    return !any || pageserve_presses_on(presses);
}

static uint32_t pageserve_press_free_room(const pageserve *driver) {
    for (uint32_t index = 0; index < PAGESERVE_PRESS_PLACES; index++) {
        if (!driver->press_rooms[index].used) return index;
    }
    return PAGESERVE_PRESS_PLACES;
}

static bool pageserve_press_running(const pageserve *driver, uint32_t person) {
    for (uint32_t index = 0; index < PAGESERVE_PRESS_PLACES; index++) {
        if (driver->press_rooms[index].used && driver->press_rooms[index].handle.person == person) return true;
    }
    return false;
}

static uint16_t pageserve_press_place_status(const pageserve *driver, uint32_t person) {
    if (driver->low_space) return PAGESERVE_PRESS_NO_SPACE;
    if (pageserve_press_running(driver, person)) return PAGESERVE_PRESS_STILL;
    return pageserve_press_free_room(driver) < PAGESERVE_PRESS_PLACES ? 0 : PAGESERVE_PRESS_FULL;
}

uint16_t pageserve_press_status(pageserve *driver, pageserve_slot *slot, const webhead_fields *fields, size_t *body_len) {
    const pageserve_asks *asks = &driver->config.asks;
    uint16_t status;
    slot->person = asks->ops->person(asks->context, (core_str_t){.ptr = slot->email, .len = slot->email_len});
    if (slot->person.standing != PAGESERVE_KNOWN) return PAGESERVE_FORBIDDEN;
    if (!pageserve_rate_take(&driver->counters, slot->person.number, PAGESERVE_KIND_CHANGE, pageserve_now(driver))) return PAGESERVE_TOO_MANY;
    if (!webhead_equal(fields->method, core_str_from_cstr(PAGESERVE_WRITING))) return PAGESERVE_METHOD;
    status = webhead_write_check(fields, driver->config.signin.site.origin, PAGESERVE_PRESS_BODY_MAX, body_len);
    return status != 0 ? status : pageserve_press_place_status(driver, slot->person.number);
}

static void pageserve_press_open(pageserve *driver, uint32_t index, uint32_t place, size_t head_bytes) {
    pageserve_slot *slot = &driver->slots[index];
    pageserve_press_room *room = &driver->press_rooms[place];
    size_t early = slot->head_len - head_bytes;
    room->used = true;
    room->connection = index;
    room->handle = (pageserve_press_handle){.person = slot->person.number, .place = place};
    room->body_got = early;
    if (early > 0) memcpy(room->body, slot->head + head_bytes, early);
    pageserve_wipe(slot->head, sizeof slot->head);
    slot->press = true;
    slot->place = place;
    slot->phase = PAGESERVE_PRESS_BODY;
    slot->deadline_ms = pageserve_later(pageserve_now(driver), PAGESERVE_BODY_MS);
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
    plis_rc_t more = plis_recv(driver->config.listener, index, (plis_room_t){&extra, 1}, &got);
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

static void pageserve_press_queue(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    driver->looks++;
    slot->order = driver->looks;
    driver->press_rooms[slot->place].handle.ticket = slot->order;
    slot->phase = PAGESERVE_WAITING;
    slot->deadline_ms = pageserve_later(pageserve_now(driver), PAGESERVE_WORK_MS);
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
    } else if (!core_buf_init(&slot->lines, slot->text, sizeof slot->text)) {
        pageserve_close(driver, index);
    } else {
        pageserve_press_queue(driver, index);
    }
}

void pageserve_read_body(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    pageserve_press_room *room = &driver->press_rooms[slot->place];
    while (slot->phase == PAGESERVE_PRESS_BODY && room->body_got < room->body_len) {
        size_t got = 0;
        size_t left = room->body_len - room->body_got;
        plis_rc_t received = plis_recv(driver->config.listener, index, (plis_room_t){room->body + room->body_got, left}, &got);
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
    if (value == PRESSBODY_FILLED) return PRESSBODY_FILLED;
    return PRESSBODY_NONE;
}

static pageserve_press pageserve_press_whole(const pageserve *driver, const pageserve_slot *slot) {
    const pageserve_press_room *room = &driver->press_rooms[slot->place];
    const pressbody *parsed = &room->parsed;
    pageserve_press press = {.handle = room->handle,
                             .tap = {.ptr = parsed->tap, .len = parsed->tap_len},
                             .thing = {.ptr = parsed->thing, .len = parsed->thing_len},
                             .seen = {.ptr = parsed->seen, .len = parsed->seen_len},
                             .fields = {.ptr = parsed->fields, .len = parsed->fields_len},
                             .email = {.ptr = slot->email, .len = slot->email_len},
                             .now_utc = slot->now_utc, .now_ms = pageserve_now(driver), .starts = driver->starts,
                             .person = slot->person,
                             .form = pageserve_press_form_of(parsed->form),
                             .has_who = parsed->has_who};
    memcpy(press.number, parsed->number, sizeof press.number);
    memcpy(press.who, parsed->who, sizeof press.who);
    return press;
}

static bool pageserve_press_begin(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    const pageserve_press press = pageserve_press_whole(driver, slot);
    pageserve_tally_press(driver);
    if (!driver->config.presses.ops->begin(driver->config.presses.context, &press)) return false;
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

void pageserve_press_drop(pageserve *driver, uint32_t index) {
    const pageserve_press_handle handle = driver->press_rooms[driver->slots[index].place].handle;
    driver->config.presses.ops->drop(driver->config.presses.context, &handle);
}

void pageserve_press_late(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    if (slot->phase == PAGESERVE_WORKING) pageserve_press_drop(driver, index);
    slot->phase = PAGESERVE_WAITING;
    pageserve_press_unknown(driver, index);
}

static bool pageserve_press_same(const pageserve_press_handle *one, const pageserve_press_handle *other) {
    return one->ticket == other->ticket && one->person == other->person && one->place == other->place;
}

static bool pageserve_press_is_ours(const pageserve *driver, uint32_t index, const pageserve_press_answer *answer) {
    const pageserve_slot *slot = &driver->slots[index];
    const pageserve_press_room *room = &driver->press_rooms[slot->place];
    const pageserve_press_handle ours = {.ticket = slot->order, .person = slot->person.number, .place = slot->place};
    return room->used && room->connection == index && pageserve_press_same(&room->handle, &ours) &&
           pageserve_press_same(&answer->handle, &ours);
}

static void pageserve_press_done(pageserve *driver, uint32_t index, const pageserve_press_answer *answer) {
    pageserve_slot *slot = &driver->slots[index];
    if (pageserve_press_is_ours(driver, index, answer)) {
        pageserve_answer_press(driver, index);
        return;
    }
    pageserve_wipe(slot->text, sizeof slot->text);
    pageserve_tally_press_strange(driver);
    pageserve_press_unknown(driver, index);
}

static void pageserve_press_step(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    const pageserve_press_handle handle = driver->press_rooms[slot->place].handle;
    pageserve_press_answer answer = {.text = &slot->lines};
    pageserve_step step = driver->config.presses.ops->step(driver->config.presses.context, &handle, &answer);
    bool sound = !core_buf_overflow(&slot->lines);
    if (step == PAGESERVE_MORE || step == PAGESERVE_WAITS) {
        slot->again_ms = step == PAGESERVE_WAITS ? pageserve_later(pageserve_now(driver), PAGESERVE_AGAIN_MS) : 0;
        if (!sound) pageserve_press_late(driver, index);
        return;
    }
    if (step == PAGESERVE_DONE && sound && core_buf_len(&slot->lines) > 0) {
        pageserve_press_done(driver, index, &answer);
    } else {
        pageserve_press_unknown(driver, index);
    }
}

void pageserve_press_work(pageserve *driver, uint32_t index) {
    if (driver->slots[index].phase == PAGESERVE_WAITING && driver->low_space) {
        pageserve_refuse_press(driver, index, PAGESERVE_PRESS_NO_SPACE);
    } else if (driver->slots[index].phase == PAGESERVE_WAITING && !pageserve_press_begin(driver, index)) {
        pageserve_press_unknown(driver, index);
    } else {
        pageserve_press_step(driver, index);
    }
    if (driver->slots[index].phase == PAGESERVE_SENDING) pageserve_send(driver, index);
}
