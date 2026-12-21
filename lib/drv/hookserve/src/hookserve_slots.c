#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/hookserve/src/hookserve_internal.h"

enum { HOOKSERVE_CONN_SHIFT = 32 };

uint64_t hookserve_now(const hookserve *driver) {
    return driver->config.mono.ops->now_ms(driver->config.mono.ctx);
}

uint64_t hookserve_later(uint64_t moment, uint64_t span) {
    return moment > UINT64_MAX - span ? UINT64_MAX : moment + span;
}

bool hookserve_late(const hookserve *driver, uint32_t index) {
    uint64_t now = hookserve_now(driver);
    const hookserve_slot_t *slot = &driver->slots[index];
    return now >= slot->deadline_ms || now >= slot->until_ms;
}

void hookserve_close(hookserve *driver, uint32_t index) {
    (void)plis_close_conn(driver->config.listener, index);
    memset(&driver->slots[index], 0, sizeof driver->slots[index]);
}

void hookserve_timeout_close(hookserve *driver, uint32_t index) {
    uint8_t product = driver->slots[index].product;
    hookserve_note_timeout(driver, product);
    hookserve_close(driver, index);
}

static bool hookserve_open_slot(hookserve *driver, uint32_t handle, bool expired) {
    hookserve_slot_t *slot;
    if (handle >= HOOKSERVE_CONNECTIONS || driver->slots[handle].phase != HOOKSERVE_PHASE_FREE) {
        (void)plis_close_conn(driver->config.listener, handle);
        return false;
    }
    if (expired) {
        (void)plis_close_conn(driver->config.listener, handle);
        hookserve_note_timeout(driver, 0);
        return true;
    }
    slot = &driver->slots[handle];
    driver->counter++;
    slot->conn = (uint64_t)driver->starts << HOOKSERVE_CONN_SHIFT | (uint64_t)driver->counter;
    slot->phase = HOOKSERVE_PHASE_HEAD;
    slot->deadline_ms = hookserve_later(hookserve_now(driver), HOOKSERVE_HEAD_MS);
    slot->until_ms = hookserve_later(hookserve_now(driver), HOOKSERVE_REQUEST_MS);
    driver->saturated_ms = hookserve_now(driver);
    return true;
}

static bool hookserve_slot_free(const hookserve *driver) {
    for (uint32_t index = 0; index < HOOKSERVE_CONNECTIONS; index++) {
        if (driver->slots[index].phase == HOOKSERVE_PHASE_FREE) return true;
    }
    return false;
}

static bool hookserve_saturated(const hookserve *driver) {
    return !hookserve_slot_free(driver);
}

static bool hookserve_queue_expired(const hookserve *driver, uint64_t now) {
    if (driver->saturated_ms == 0) return false;
    return now >= hookserve_later(driver->saturated_ms, HOOKSERVE_QUEUE_MS);
}

static bool hookserve_accept_one(hookserve *driver) {
    uint32_t handle = 0;
    uint64_t now = hookserve_now(driver);
    bool expired = hookserve_queue_expired(driver, now);
    if (plis_accept(driver->config.listener, &handle) != PLIS_OK) return false;
    if (!hookserve_open_slot(driver, handle, expired)) return true;
    if (!expired) hookserve_service(driver, handle);
    return true;
}

void hookserve_accept(hookserve *driver) {
    uint64_t now = hookserve_now(driver);
    if (driver->starts == 0) return;
    while (hookserve_slot_free(driver) && driver->counter < UINT32_MAX &&
           hookserve_accept_one(driver)) {
    }
    if (hookserve_saturated(driver)) {
        if (driver->saturated_ms == 0) driver->saturated_ms = now;
    } else {
        driver->saturated_ms = 0;
    }
}

void hookserve_restart(hookserve *driver, uint64_t starts) {
    for (uint32_t index = 0; index < HOOKSERVE_CONNECTIONS; index++) {
        if (driver->slots[index].phase != HOOKSERVE_PHASE_FREE) hookserve_close(driver, index);
    }
    memset(driver->rates, 0, sizeof driver->rates);
    memset(driver->key_bytes, 0, sizeof driver->key_bytes);
    driver->starts = starts;
    driver->counter = 0;
    driver->saturated_ms = 0;
}

static void hookserve_service_sending(hookserve *driver, uint32_t index) {
    if (hookserve_late(driver, index)) {
        hookserve_close(driver, index);
    } else {
        hookserve_send(driver, index);
    }
}

void hookserve_service(hookserve *driver, uint32_t index) {
    hookserve_slot_t *slot = &driver->slots[index];
    if (slot->phase == HOOKSERVE_PHASE_FREE) return;
    if (slot->phase == HOOKSERVE_PHASE_SENDING) {
        hookserve_service_sending(driver, index);
        return;
    }
    if (hookserve_late(driver, index)) {
        hookserve_timeout_close(driver, index);
        return;
    }
    if (slot->phase == HOOKSERVE_PHASE_HEAD) {
        hookserve_read_head(driver, index);
    } else if (slot->phase == HOOKSERVE_PHASE_BODY) {
        hookserve_read_body(driver, index);
    }
}
