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
    pageserve_tally_troubles(driver, &slot->target);
    if (!core_buf_init(&slot->lines, slot->text, sizeof slot->text)) {
        pageserve_close(driver, index);
        return;
    }
    driver->looks++;
    slot->order = driver->looks;
    slot->phase = PAGESERVE_WAITING;
    slot->deadline_ms = pageserve_later(pageserve_now(driver), PAGESERVE_WORK_MS);
}

static uint32_t pageserve_look_next(const pageserve *driver) {
    uint32_t found = PAGESERVE_CONNECTIONS;
    for (uint32_t index = 0; index < PAGESERVE_CONNECTIONS; index++) {
        const pageserve_slot *slot = &driver->slots[index];
        if (slot->phase == PAGESERVE_WORKING) return index;
        if (slot->phase != PAGESERVE_WAITING) continue;
        if (found == PAGESERVE_CONNECTIONS || slot->order < driver->slots[found].order) found = index;
    }
    return found;
}

static bool pageserve_look_begin(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    const pageserve_target *target = &slot->target;
    pageserve_ask ask = {.address = {.ptr = target->address, .len = target->address_len},
                         .from = {.ptr = target->from, .len = target->from_len},
                         .holds = {.ptr = target->holds, .len = target->holds_len},
                         .email = {.ptr = slot->email, .len = slot->email_len},
                         .person = slot->person, .wide = target->wide, .line = target->line, .ground = target->ground,
                         .now_utc = slot->now_utc, .starts = driver->starts, .counter = slot->order};
    if (!driver->config.asks.begin(driver->config.asks.context, &ask)) return false;
    slot->phase = PAGESERVE_WORKING;
    return true;
}

static void pageserve_look_failed(pageserve *driver, uint32_t index) {
    pageserve_tally_failed(driver, index);
    pageserve_refuse(driver, index, PAGESERVE_UNAVAILABLE);
}

void pageserve_look_late(pageserve *driver, uint32_t index) {
    bool working = driver->slots[index].phase == PAGESERVE_WORKING;
    pageserve_look_failed(driver, index);
    if (working) driver->config.asks.drop(driver->config.asks.context);
}

static void pageserve_look_step(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    uint64_t start = pageserve_now(driver);
    pageserve_step step = driver->config.asks.step(driver->config.asks.context, &slot->lines);
    bool sound = !core_buf_overflow(&slot->lines);
    pageserve_tally_step(driver, index, pageserve_now(driver) - start);
    if (step == PAGESERVE_MORE) {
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
    if (driver->slots[index].phase == PAGESERVE_WAITING && !pageserve_look_begin(driver, index)) {
        pageserve_tally_refused(driver, PAGESERVE_BAD_REQUEST);
        pageserve_refuse(driver, index, PAGESERVE_BAD_REQUEST);
    } else {
        pageserve_look_step(driver, index);
    }
    if (driver->slots[index].phase == PAGESERVE_SENDING) pageserve_send(driver, index);
}
