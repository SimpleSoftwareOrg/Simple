#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/mediaserve/src/mserve_internal.h"

enum { CONN_SHIFT = 32 };

void mserve_wipe(void *memory, size_t bytes) {
    volatile unsigned char *cursor = memory;
    for (size_t index = 0; index < bytes; index++) cursor[index] = 0;
}

uint64_t mserve_now(const mserve *driver) {
    return driver->config.mono.ops->now_ms(driver->config.mono.ctx);
}

uint64_t mserve_later(uint64_t moment, uint64_t span) {
    return moment > UINT64_MAX - span ? UINT64_MAX : moment + span;
}

uint32_t mserve_find(const mserve *driver, uint64_t conn) {
    for (uint32_t index = 0; index < MSERVE_CONNECTIONS; index++) {
        if (driver->slots[index].phase != MSERVE_FREE && driver->slots[index].conn == conn) return index;
    }
    return MSERVE_CONNECTIONS;
}

bool mserve_crowded(const mserve *driver, uint32_t index) {
    const mbook_email *email = &driver->slots[index].email;
    uint32_t count = 0;
    for (uint32_t other = 0; other < MSERVE_CONNECTIONS; other++) {
        const mserve_slot *slot = &driver->slots[other];
        bool serving = other != index && slot->phase != MSERVE_FREE && slot->phase != MSERVE_DRAINING;
        if (serving && mbook_email_same(&slot->email, email)) count++;
    }
    return count >= MSERVE_PERSON_CONNECTIONS;
}

static void clear(mserve_slot *slot) {
    memset(slot, 0, sizeof *slot);
}

void mserve_close(mserve *driver, uint32_t index) {
    mserve_stream_end(driver, index, MBOOK_END_PART);
    plis_drop_conn(driver->config.listener, index);
    clear(&driver->slots[index]);
}

bool mserve_open_slot(mserve *driver, uint32_t handle) {
    mserve_slot *slot;
    if (handle >= MSERVE_CONNECTIONS || driver->slots[handle].phase != MSERVE_FREE) {
        plis_drop_conn(driver->config.listener, handle);
        return false;
    }
    slot = &driver->slots[handle];
    driver->counter++;
    slot->conn = driver->starts << CONN_SHIFT | driver->counter;
    slot->phase = MSERVE_READING;
    slot->deadline_ms = mserve_later(mserve_now(driver), MSERVE_REQUEST_MS);
    return true;
}

static bool slot_free(const mserve *driver) {
    for (uint32_t index = 0; index < MSERVE_CONNECTIONS; index++) {
        if (driver->slots[index].phase == MSERVE_FREE) return true;
    }
    return false;
}

void mserve_accept(mserve *driver) {
    uint32_t handle = 0;
    if (driver->starts == 0) return;
    while (slot_free(driver) && driver->counter < UINT32_MAX && plis_accept(driver->config.listener, &handle) == PLIS_OK) {
        if (!mserve_open_slot(driver, handle)) return;
        mserve_service(driver, handle);
    }
}

void mserve_restart(mserve *driver, uint64_t starts) {
    for (uint32_t index = 0; index < MSERVE_CONNECTIONS; index++) {
        if (driver->slots[index].phase != MSERVE_FREE) mserve_close(driver, index);
    }
    memset(&driver->permits, 0, sizeof driver->permits);
    memset(&driver->rates, 0, sizeof driver->rates);
    memset(driver->flights, 0, sizeof driver->flights);
    mserve_store_restart(driver);
    driver->starts = starts;
    driver->counter = 0;
}
