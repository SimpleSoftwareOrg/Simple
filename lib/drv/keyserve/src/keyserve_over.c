#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/keyserve/src/keyserve_internal.h"

bool keyserve_is_fresh(const keyserve_slot *slot) {
    return slot->phase == KEYSERVE_HEAD && slot->head_len == 0;
}

static bool keyserve_slot_rests(const keyserve_slot *slot) {
    return slot->phase == KEYSERVE_FREE || keyserve_is_fresh(slot) || slot->phase == KEYSERVE_DRAINING;
}

static drv_patience keyserve_slot_holds(const keyserve_slot *slot) {
    if (slot->phase == KEYSERVE_SENDING && slot->blocked) return DRV_WAITS_FOR_NO_ANSWER;
    if (slot->phase == KEYSERVE_BODY) return DRV_WAITS_FOR_NO_REQUEST;
    return slot->phase == KEYSERVE_HEAD && slot->head_len > 0 ? DRV_WAITS_FOR_NO_REQUEST : DRV_WAITS;
}

bool keyserve_calm(const void *self, drv_patience patience) {
    const keyserve *driver = self;
    if (driver == NULL) return true;
    for (uint32_t index = 0; index < KEYSERVE_CONNECTIONS; index++) {
        if (keyserve_slot_holds(&driver->slots[index]) > patience) return false;
    }
    return true;
}

void keyserve_let_go(void *self, drv_patience patience) {
    keyserve *driver = self;
    if (driver == NULL) return;
    for (uint32_t index = 0; index < KEYSERVE_CONNECTIONS; index++) {
        const drv_patience holds = keyserve_slot_holds(&driver->slots[index]);
        if (holds != DRV_WAITS && holds <= patience) keyserve_close(driver, index);
    }
}

bool keyserve_rests(const void *self) {
    const keyserve *driver = self;
    if (driver == NULL) return true;
    for (uint32_t index = 0; index < KEYSERVE_CONNECTIONS; index++) {
        if (!keyserve_slot_rests(&driver->slots[index])) return false;
    }
    return true;
}

drv_open keyserve_still_open(const keyserve *driver) {
    drv_open open = {.fresh = 0};
    for (uint32_t index = 0; driver != NULL && index < KEYSERVE_CONNECTIONS; index++) {
        if (keyserve_is_fresh(&driver->slots[index])) open.fresh |= 1u << index;
        if (driver->slots[index].phase == KEYSERVE_DRAINING) open.answered |= 1u << index;
    }
    return open;
}

void keyserve_take_over(keyserve *driver, drv_open left) {
    if (driver == NULL || driver->config.host == NULL) return;
    if (driver->starts == 0) keyserve_restart(driver, evhost_starts(driver->config.host));
    for (uint32_t index = 0; index < KEYSERVE_CONNECTIONS; index++) {
        const uint32_t bit = 1u << index;
        if (((left.fresh | left.answered) & bit) == 0 || !keyserve_open_slot(driver, index)) continue;
        if ((left.answered & bit) == 0) continue;
        driver->slots[index].phase = KEYSERVE_DRAINING;
        driver->slots[index].deadline_ms = keyserve_later(keyserve_now(driver), KEYSERVE_DRAIN_MS);
    }
}
