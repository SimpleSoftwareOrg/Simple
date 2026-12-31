#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/mediaserve/src/mserve_internal.h"

bool mserve_is_fresh(const mserve_slot *slot) {
    return slot->phase == MSERVE_READING && slot->head_len == 0;
}

static bool mserve_slot_rests(const mserve_slot *slot) {
    return slot->phase == MSERVE_FREE || mserve_is_fresh(slot) || slot->phase == MSERVE_DRAINING;
}

static bool mserve_row_rests(const mserve *driver, uint32_t row) {
    const mbook_stage stage = driver->uploads.rows[row].stage;
    return stage == MBOOK_STAGE_FREE || (stage == MBOOK_STAGE_CLEARING && driver->jobs[row].wait != MSERVE_NOTHING_LEFT);
}

static bool mserve_owes(const mserve *driver) {
    upload_sent record;
    for (uint32_t row = 0; row < MBOOK_UPLOADS; row++) {
        if (!mserve_row_rests(driver, row)) return true;
    }
    return mbook_permit_ended(&driver->permits, &record) != MBOOK_NONE;
}

static bool mserve_slot_drops(const mserve_slot *slot) {
    if (slot->phase == MSERVE_READING) return slot->head_len > 0;
    if (slot->phase == MSERVE_RECEIVING) return slot->request.path.route != MEDIA_ROUTE_PART;
    return slot->phase == MSERVE_SENDING && slot->blocked;
}

void mserve_drop_slow(void *self, uint64_t now_ms) {
    mserve *driver = self;
    if (driver == NULL) return;
    for (uint32_t index = 0; index < MSERVE_CONNECTIONS; index++) {
        const mserve_slot *slot = &driver->slots[index];
        if (now_ms >= slot->deadline_ms && mserve_slot_drops(slot)) mserve_close(driver, index);
    }
}

bool mserve_rests(const void *self) {
    const mserve *driver = self;
    if (driver == NULL || driver->config.host == NULL) return true;
    if (mserve_owes(driver)) return false;
    for (uint32_t index = 0; index < MSERVE_CONNECTIONS; index++) {
        if (!mserve_slot_rests(&driver->slots[index])) return false;
    }
    return true;
}

drv_open mserve_still_open(const mserve *driver) {
    drv_open open = {.fresh = 0};
    for (uint32_t index = 0; driver != NULL && index < MSERVE_CONNECTIONS; index++) {
        if (mserve_is_fresh(&driver->slots[index])) open.fresh |= 1u << index;
        if (driver->slots[index].phase == MSERVE_DRAINING) open.answered |= 1u << index;
    }
    return open;
}

void mserve_take_over(mserve *driver, drv_open left) {
    if (driver == NULL || driver->config.host == NULL) return;
    if (driver->starts == 0) mserve_restart(driver, evhost_starts(driver->config.host));
    for (uint32_t index = 0; index < MSERVE_CONNECTIONS; index++) {
        const uint32_t bit = 1u << index;
        if (((left.fresh | left.answered) & bit) == 0 || !mserve_open_slot(driver, index)) continue;
        if ((left.answered & bit) == 0) continue;
        driver->slots[index].phase = MSERVE_DRAINING;
        driver->slots[index].deadline_ms = mserve_later(mserve_now(driver), MSERVE_DRAIN_MS);
    }
}
