#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/pageserve/src/pageserve_internal.h"

bool pageserve_looking(const pageserve_slot *slot) {
    return slot->phase == PAGESERVE_WAITING || slot->phase == PAGESERVE_WORKING;
}

void pageserve_look_enter(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    pageserve_wipe(slot->head, sizeof slot->head);
    if (!slot->target.ahead) pageserve_tally_troubles(driver, &slot->target);
    if (!core_buf_init(&slot->lines, slot->text, sizeof slot->text)) {
        pageserve_close(driver, index);
        return;
    }
    driver->looks++;
    slot->order = driver->looks;
    slot->phase = PAGESERVE_WAITING;
    slot->deadline_ms = pageserve_later(pageserve_now(driver), PAGESERVE_WORK_MS);
}

static uint32_t pageserve_places(const pageserve *driver) {
    const pageserve_asks *asks = &driver->config.asks;
    return asks->ops == NULL || asks->ops->turn_to == NULL ? 1 : asks->places;
}

void pageserve_turn_to(const pageserve *driver, uint32_t index) {
    const pageserve_asks *asks = &driver->config.asks;
    if (asks->ops != NULL && asks->ops->turn_to != NULL) asks->ops->turn_to(asks->context, driver->slots[index].place);
}

static bool pageserve_place_taken(const pageserve *driver, uint32_t place) {
    for (uint32_t index = 0; index < PAGESERVE_CONNECTIONS; index++) {
        const pageserve_slot *slot = &driver->slots[index];
        if (!slot->press && slot->phase == PAGESERVE_WORKING && slot->place == place) return true;
    }
    return false;
}

static uint32_t pageserve_place_free(const pageserve *driver) {
    uint32_t place = 0;
    while (place < pageserve_places(driver) && pageserve_place_taken(driver, place)) place++;
    return place;
}

static uint32_t pageserve_places_left(const pageserve *driver) {
    uint32_t left = 0;
    for (uint32_t place = 0; place < pageserve_places(driver); place++) left += pageserve_place_taken(driver, place) ? 0u : 1u;
    return left;
}

static bool pageserve_look_begins(const pageserve *driver, const pageserve_slot *slot, uint32_t left) {
    if (slot->phase != PAGESERVE_WAITING) return false;
    return left > (pageserve_viewing(slot) && pageserve_places(driver) > 1 ? 1u : 0u);
}

static bool pageserve_slot_ready(const pageserve *driver, const pageserve_slot *slot, uint64_t now, uint32_t left) {
    if (slot->phase == PAGESERVE_WORKING) return now >= slot->again_ms;
    return slot->press ? slot->phase == PAGESERVE_WAITING : pageserve_look_begins(driver, slot, left);
}

static void pageserve_pick_better(const pageserve *driver, uint32_t index, uint32_t *best) {
    if (*best == PAGESERVE_CONNECTIONS || driver->slots[index].order < driver->slots[*best].order) *best = index;
}

static uint32_t pageserve_look_next(const pageserve *driver) {
    uint32_t best_look = PAGESERVE_CONNECTIONS;
    uint32_t best_press = PAGESERVE_CONNECTIONS;
    uint64_t now = pageserve_now(driver);
    uint32_t left = pageserve_places_left(driver);
    for (uint32_t index = 0; index < PAGESERVE_CONNECTIONS; index++) {
        const pageserve_slot *slot = &driver->slots[index];
        if (!pageserve_slot_ready(driver, slot, now, left)) continue;
        pageserve_pick_better(driver, index, slot->press ? &best_press : &best_look);
    }
    if (best_press < PAGESERVE_CONNECTIONS && (best_look == PAGESERVE_CONNECTIONS || driver->press_turn)) return best_press;
    return best_look;
}

bool pageserve_look_due(const pageserve *driver) {
    return pageserve_look_next(driver) < PAGESERVE_CONNECTIONS;
}

static bool pageserve_look_begin(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    const pageserve_target *target = &slot->target;
    pageserve_ask ask = {.address = {.ptr = target->address, .len = target->address_len},
                         .from = {.ptr = target->from, .len = target->from_len},
                         .holds = {.ptr = target->holds, .len = target->holds_len},
                         .was = {.ptr = target->was, .len = target->was_len},
                         .email = {.ptr = slot->email, .len = slot->email_len},
                         .person = slot->person, .wide = target->wide, .line = target->line, .ground = target->ground,
                         .emoji = target->emoji, .charts = target->charts,
                         .now_utc = slot->now_utc, .starts = driver->starts, .counter = slot->order};
    slot->place = pageserve_place_free(driver);
    pageserve_turn_to(driver, index);
    plis_begins(driver->config.listener, index);
    if (!driver->config.asks.ops->begin(driver->config.asks.context, &ask)) return false;
    slot->phase = PAGESERVE_WORKING;
    return true;
}

static void pageserve_look_failed(pageserve *driver, uint32_t index) {
    pageserve_tally_failed(driver, index);
    pageserve_refuse(driver, index, PAGESERVE_UNAVAILABLE);
}

void pageserve_look_late(pageserve *driver, uint32_t index) {
    bool working = driver->slots[index].phase == PAGESERVE_WORKING;
    if (working) pageserve_turn_to(driver, index);
    pageserve_look_failed(driver, index);
    if (working) driver->config.asks.ops->drop(driver->config.asks.context);
}

static void pageserve_look_step(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    uint64_t start = pageserve_now(driver);
    pageserve_turn_to(driver, index);
    pageserve_step step = driver->config.asks.ops->step(driver->config.asks.context, &slot->lines);
    bool sound = !core_buf_overflow(&slot->lines);
    pageserve_tally_step(driver, index, pageserve_now(driver) - start);
    if (step == PAGESERVE_MORE || step == PAGESERVE_WAITS) {
        slot->again_ms = step == PAGESERVE_WAITS ? pageserve_later(pageserve_now(driver), PAGESERVE_AGAIN_MS) : 0;
        if (!sound) pageserve_look_late(driver, index);
        return;
    }
    if (step == PAGESERVE_DONE && sound && core_buf_len(&slot->lines) > 0) {
        pageserve_tally_done(driver, index);
        pageserve_answer_lines(driver, index);
    } else {
        pageserve_look_failed(driver, index);
    }
}

void pageserve_look_work(pageserve *driver) {
    uint32_t index = pageserve_look_next(driver);
    if (index == PAGESERVE_CONNECTIONS) return;
    if (driver->slots[index].press) {
        driver->press_turn = false;
        pageserve_press_work(driver, index);
        return;
    }
    driver->press_turn = true;
    if (driver->slots[index].phase == PAGESERVE_WAITING && !pageserve_look_begin(driver, index)) {
        if (!pageserve_viewing(&driver->slots[index]) && !driver->slots[index].target.ahead) pageserve_tally_refused(driver, PAGESERVE_BAD_REQUEST);
        pageserve_refuse(driver, index, PAGESERVE_BAD_REQUEST);
    } else {
        pageserve_look_step(driver, index);
    }
    if (driver->slots[index].phase == PAGESERVE_SENDING) pageserve_send(driver, index);
}
