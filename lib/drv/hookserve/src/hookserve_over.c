#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/hookserve/src/hookserve_internal.h"

bool hookserve_is_fresh(const hookserve_slot_t *slot) {
    return slot->phase == HOOKSERVE_PHASE_HEAD && slot->head_len == 0;
}

static bool hookserve_slot_rests(const hookserve_slot_t *slot) {
    return slot->phase == HOOKSERVE_PHASE_FREE || hookserve_is_fresh(slot);
}

static drv_patience hookserve_slot_holds(const hookserve_slot_t *slot) {
    if (slot->phase == HOOKSERVE_PHASE_SENDING && slot->blocked) return DRV_WAITS_FOR_NO_ANSWER;
    if (slot->phase == HOOKSERVE_PHASE_BODY) return DRV_WAITS_FOR_NO_REQUEST;
    return slot->phase == HOOKSERVE_PHASE_HEAD && slot->head_len > 0 ? DRV_WAITS_FOR_NO_REQUEST : DRV_WAITS;
}

bool hookserve_calm(const void *self, drv_patience patience) {
    const hookserve *driver = self;
    if (driver == NULL) return true;
    for (uint32_t index = 0; index < HOOKSERVE_CONNECTIONS; index++) {
        if (hookserve_slot_holds(&driver->slots[index]) > patience) return false;
    }
    return true;
}

void hookserve_let_go(void *self, drv_patience patience) {
    hookserve *driver = self;
    if (driver == NULL) return;
    for (uint32_t index = 0; index < HOOKSERVE_CONNECTIONS; index++) {
        const drv_patience holds = hookserve_slot_holds(&driver->slots[index]);
        if (holds != DRV_WAITS && holds <= patience) hookserve_close(driver, index);
    }
}

bool hookserve_rests(const void *self) {
    const hookserve *driver = self;
    if (driver == NULL) return true;
    for (uint32_t index = 0; index < HOOKSERVE_CONNECTIONS; index++) {
        if (!hookserve_slot_rests(&driver->slots[index])) return false;
    }
    return true;
}

drv_open hookserve_still_open(const hookserve *driver) {
    drv_open open = {.fresh = 0};
    for (uint32_t index = 0; driver != NULL && index < HOOKSERVE_CONNECTIONS; index++) {
        if (hookserve_is_fresh(&driver->slots[index])) open.fresh |= 1u << index;
    }
    return open;
}

void hookserve_take_over(hookserve *driver, drv_open left) {
    if (driver == NULL || driver->config.host == NULL) return;
    if (driver->starts == 0) hookserve_restart(driver, evhost_starts(driver->config.host));
    for (uint32_t index = 0; index < HOOKSERVE_CONNECTIONS; index++) {
        if ((left.fresh >> index & 1u) != 0 && !hookserve_open_slot(driver, index)) continue;
    }
}
