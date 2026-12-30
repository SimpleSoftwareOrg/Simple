#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/keyserve/src/keyserve_internal.h"

enum { KEYSERVE_DISCARDS = 16 };

void keyserve_wipe(void *memory, size_t bytes) {
    volatile unsigned char *cursor = memory;
    for (size_t index = 0; index < bytes; index++) cursor[index] = 0;
}

uint64_t keyserve_now(const keyserve *driver) {
    return driver->config.mono.ops->now_ms(driver->config.mono.ctx);
}

uint64_t keyserve_later(uint64_t moment, uint64_t span) {
    return moment > UINT64_MAX - span ? UINT64_MAX : moment + span;
}

void keyserve_close(keyserve *driver, uint32_t index) {
    plis_drop_conn(driver->config.listener, index);
    keyserve_wipe(&driver->slots[index], sizeof driver->slots[index]);
}

bool keyserve_open_slot(keyserve *driver, uint32_t handle) {
    keyserve_slot *slot;
    if (handle >= KEYSERVE_CONNECTIONS || driver->slots[handle].phase != KEYSERVE_FREE) {
        plis_drop_conn(driver->config.listener, handle);
        return false;
    }
    slot = &driver->slots[handle];
    slot->phase = KEYSERVE_HEAD;
    slot->deadline_ms = keyserve_later(keyserve_now(driver), KEYSERVE_HEAD_MS);
    return true;
}

static bool keyserve_slot_free(const keyserve *driver) {
    for (uint32_t index = 0; index < KEYSERVE_CONNECTIONS; index++) {
        if (driver->slots[index].phase == KEYSERVE_FREE) return true;
    }
    return false;
}

void keyserve_accept(keyserve *driver) {
    if (driver->starts == 0) return;
    for (uint32_t round = 0; round < KEYSERVE_CONNECTIONS && keyserve_slot_free(driver); round++) {
        uint32_t handle = 0;
        if (plis_accept(driver->config.listener, &handle) != PLIS_OK) return;
        if (!keyserve_open_slot(driver, handle)) return;
        keyserve_service(driver, handle);
    }
}

void keyserve_close_all(keyserve *driver) {
    for (uint32_t index = 0; index < KEYSERVE_CONNECTIONS; index++) {
        if (driver->slots[index].phase != KEYSERVE_FREE) keyserve_close(driver, index);
    }
}

void keyserve_restart(keyserve *driver, uint64_t starts) {
    keyserve_close_all(driver);
    keyserve_wipe(driver->held, sizeof driver->held);
    driver->inlet.holding = false;
    driver->inlet.held_len = 0;
    memset(driver->rates, 0, sizeof driver->rates);
    memset(&driver->opening, 0, sizeof driver->opening);
    driver->starts = starts;
}

bool keyserve_discard_ended(keyserve *driver, uint32_t index) {
    keyserve_slot *slot = &driver->slots[index];
    for (uint32_t round = 0; round < KEYSERVE_DISCARDS; round++) {
        size_t got = 0;
        plis_rc_t received = plis_recv(driver->config.listener, index, (plis_room_t){slot->head, sizeof slot->head}, &got);
        keyserve_wipe(slot->head, sizeof slot->head);
        if (received == PLIS_AGAIN) return false;
        if (received != PLIS_OK || got == 0) return true;
    }
    return false;
}

static void keyserve_drain(keyserve *driver, uint32_t index) {
    if (keyserve_discard_ended(driver, index)) keyserve_close(driver, index);
}

void keyserve_service(keyserve *driver, uint32_t index) {
    const keyserve_slot *slot = &driver->slots[index];
    if (slot->phase == KEYSERVE_FREE) return;
    if (keyserve_now(driver) >= slot->deadline_ms) {
        keyserve_close(driver, index);
        return;
    }
    if (slot->phase == KEYSERVE_HEAD && !(driver->shut && keyserve_is_fresh(slot))) keyserve_read_head(driver, index);
    if (slot->phase == KEYSERVE_BODY) keyserve_read_body(driver, index);
    if (slot->phase == KEYSERVE_SENDING) keyserve_send(driver, index);
    if (slot->phase == KEYSERVE_DRAINING) keyserve_drain(driver, index);
}
