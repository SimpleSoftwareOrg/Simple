#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/pageserve/src/pageserve_internal.h"

bool pageserve_is_fresh(const pageserve_slot *slot) {
    return slot->phase == PAGESERVE_HEAD && slot->head_len == 0;
}

static bool pageserve_slot_rests(const pageserve_slot *slot) {
    return slot->phase == PAGESERVE_FREE || pageserve_is_fresh(slot) || slot->phase == PAGESERVE_DRAINING;
}

static drv_patience pageserve_slot_holds(const pageserve_slot *slot) {
    if (slot->phase == PAGESERVE_SENDING && slot->blocked) return DRV_WAITS_FOR_NO_ANSWER;
    if (slot->phase == PAGESERVE_PRESS_BODY) return DRV_WAITS_FOR_NO_REQUEST;
    return slot->phase == PAGESERVE_HEAD && slot->head_len > 0 ? DRV_WAITS_FOR_NO_REQUEST : DRV_WAITS;
}

bool pageserve_calm(const void *self, drv_patience patience) {
    const pageserve *driver = self;
    if (driver == NULL) return true;
    for (uint32_t index = 0; index < PAGESERVE_CONNECTIONS; index++) {
        if (pageserve_slot_holds(&driver->slots[index]) > patience) return false;
    }
    return true;
}

void pageserve_let_go(void *self, drv_patience patience) {
    pageserve *driver = self;
    if (driver == NULL) return;
    for (uint32_t index = 0; index < PAGESERVE_CONNECTIONS; index++) {
        const drv_patience holds = pageserve_slot_holds(&driver->slots[index]);
        if (holds != DRV_WAITS && holds <= patience) pageserve_close(driver, index);
    }
}

bool pageserve_rests(const void *self) {
    const pageserve *driver = self;
    if (driver == NULL) return true;
    for (uint32_t index = 0; index < PAGESERVE_CONNECTIONS; index++) {
        if (!pageserve_slot_rests(&driver->slots[index])) return false;
    }
    return true;
}

drv_open pageserve_still_open(const pageserve *driver) {
    drv_open open = {.fresh = 0};
    for (uint32_t index = 0; driver != NULL && index < PAGESERVE_CONNECTIONS; index++) {
        if (pageserve_is_fresh(&driver->slots[index])) open.fresh |= 1u << index;
        if (driver->slots[index].phase == PAGESERVE_DRAINING) open.answered |= 1u << index;
    }
    return open;
}

void pageserve_take_over(pageserve *driver, drv_open left) {
    if (driver == NULL || driver->config.host == NULL) return;
    if (driver->starts == 0) pageserve_restart(driver, evhost_starts(driver->config.host));
    driver->listening = true;
    for (uint32_t index = 0; index < PAGESERVE_CONNECTIONS; index++) {
        const uint32_t bit = 1u << index;
        if (((left.fresh | left.answered) & bit) == 0 || !pageserve_open_slot(driver, index)) continue;
        if ((left.answered & bit) == 0) continue;
        driver->slots[index].phase = PAGESERVE_DRAINING;
        driver->slots[index].deadline_ms = pageserve_later(pageserve_now(driver), PAGESERVE_DRAIN_MS);
    }
}
