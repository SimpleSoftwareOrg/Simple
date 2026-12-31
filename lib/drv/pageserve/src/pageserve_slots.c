#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/pageserve/src/pageserve_internal.h"

enum { PAGESERVE_DISCARDS = 16 };

void pageserve_wipe(void *memory, size_t bytes) {
    volatile unsigned char *cursor = memory;
    for (size_t index = 0; index < bytes; index++) cursor[index] = 0;
}

uint64_t pageserve_now(const pageserve *driver) {
    return driver->config.mono.ops->now_ms(driver->config.mono.ctx);
}

uint64_t pageserve_later(uint64_t moment, uint64_t span) {
    return moment > UINT64_MAX - span ? UINT64_MAX : moment + span;
}

void pageserve_give_up(pageserve *driver, uint32_t index) {
    pageserve_press_free(driver, index);
    plis_drop_conn(driver->config.listener, index);
    pageserve_wipe(&driver->slots[index], sizeof driver->slots[index]);
    driver->ended_ms = pageserve_now(driver);
}

void pageserve_close(pageserve *driver, uint32_t index) {
    const pageserve_slot *slot = &driver->slots[index];
    if (slot->phase == PAGESERVE_WORKING) {
        if (slot->press) {
            pageserve_press_drop(driver, index);
        } else {
            pageserve_turn_to(driver, index);
            driver->config.asks.ops->drop(driver->config.asks.context);
        }
    }
    pageserve_give_up(driver, index);
}

bool pageserve_open_slot(pageserve *driver, uint32_t handle) {
    pageserve_slot *slot;
    if (handle >= PAGESERVE_CONNECTIONS || driver->slots[handle].phase != PAGESERVE_FREE) {
        plis_drop_conn(driver->config.listener, handle);
        return false;
    }
    slot = &driver->slots[handle];
    slot->phase = PAGESERVE_HEAD;
    slot->outside_ms = driver->outside_ms;
    slot->began_ms = pageserve_now(driver);
    slot->began_ms -= slot->began_ms < slot->outside_ms ? slot->began_ms : slot->outside_ms;
    slot->deadline_ms = pageserve_later(pageserve_now(driver), PAGESERVE_HEAD_MS);
    return true;
}

static bool pageserve_slot_free(const pageserve *driver) {
    for (uint32_t index = 0; index < PAGESERVE_CONNECTIONS; index++) {
        if (driver->slots[index].phase == PAGESERVE_FREE) return true;
    }
    return false;
}

void pageserve_accept(pageserve *driver) {
    for (uint32_t round = 0; round < PAGESERVE_CONNECTIONS && pageserve_slot_free(driver); round++) {
        uint32_t handle = 0;
        if (plis_accept(driver->config.listener, &handle) != PLIS_OK) return;
        if (!pageserve_open_slot(driver, handle)) return;
        pageserve_service(driver, handle);
    }
}

void pageserve_close_all(pageserve *driver) {
    for (uint32_t index = 0; index < PAGESERVE_CONNECTIONS; index++) {
        if (driver->slots[index].phase != PAGESERVE_FREE) pageserve_close(driver, index);
    }
}

void pageserve_restart(pageserve *driver, uint64_t starts) {
    pageserve_close_all(driver);
    driver->starts = starts;
}

bool pageserve_discard_ended(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    for (uint32_t round = 0; round < PAGESERVE_DISCARDS; round++) {
        size_t got = 0;
        plis_rc_t received = plis_recv(driver->config.listener, index, (plis_room_t){slot->head, sizeof slot->head}, &got);
        pageserve_wipe(slot->head, got < sizeof slot->head ? got : sizeof slot->head);
        if (received == PLIS_AGAIN) return false;
        if (received != PLIS_OK || got == 0) return true;
    }
    return false;
}

static void pageserve_watch(pageserve *driver, uint32_t index) {
    if (pageserve_discard_ended(driver, index)) pageserve_close(driver, index);
}

static void pageserve_time_over(pageserve *driver, uint32_t index) {
    if (pageserve_looking(&driver->slots[index])) {
        if (driver->slots[index].press) {
            pageserve_press_late(driver, index);
        } else {
            pageserve_look_late(driver, index);
        }
        if (driver->slots[index].phase == PAGESERVE_SENDING) pageserve_send(driver, index);
    } else {
        pageserve_close(driver, index);
    }
}

void pageserve_service(pageserve *driver, uint32_t index) {
    const pageserve_slot *slot = &driver->slots[index];
    if (slot->phase == PAGESERVE_FREE) return;
    if (pageserve_now(driver) >= slot->deadline_ms) {
        pageserve_time_over(driver, index);
        return;
    }
    if (slot->phase == PAGESERVE_HEAD && !(driver->shut && pageserve_is_fresh(slot))) pageserve_read_head(driver, index);
    if (slot->phase == PAGESERVE_PRESS_BODY) pageserve_read_body(driver, index);
    if (slot->phase == PAGESERVE_SENDING) pageserve_send(driver, index);
    if (slot->phase == PAGESERVE_DRAINING || pageserve_looking(slot)) pageserve_watch(driver, index);
}
