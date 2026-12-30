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

static bool pageserve_slot_calm(const pageserve_slot *slot) {
    if (slot->phase == PAGESERVE_HEAD) return slot->head_len == 0;
    return slot->phase != PAGESERVE_PRESS_BODY && !(slot->phase == PAGESERVE_SENDING && slot->blocked);
}

bool pageserve_calm(const void *self) {
    const pageserve *driver = self;
    if (driver == NULL) return true;
    for (uint32_t index = 0; index < PAGESERVE_CONNECTIONS; index++) {
        if (!pageserve_slot_calm(&driver->slots[index])) return false;
    }
    return true;
}

void pageserve_let_go(void *self) {
    pageserve *driver = self;
    if (driver == NULL) return;
    for (uint32_t index = 0; index < PAGESERVE_CONNECTIONS; index++) {
        const pageserve_slot *slot = &driver->slots[index];
        if (slot->phase == PAGESERVE_PRESS_BODY || (slot->phase == PAGESERVE_HEAD && slot->head_len > 0)) pageserve_give_up(driver, index);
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
