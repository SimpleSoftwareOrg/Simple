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

static bool mserve_holds_a_row(const mserve *driver, drv_patience patience) {
    for (uint32_t row = 0; row < MBOOK_UPLOADS; row++) {
        const bool is_taking = driver->uploads.rows[row].stage == MBOOK_STAGE_TAKING;
        if (!mserve_row_rests(driver, row) && !(is_taking && patience >= DRV_WAITS_FOR_NO_UPLOAD)) return true;
    }
    return false;
}

static bool mserve_is_kept(const mserve_slot *slot) {
    const media_route route = slot->request.path.route;
    return route == MEDIA_ROUTE_OPEN || route == MEDIA_ROUTE_PART || route == MEDIA_ROUTE_DONE || route == MEDIA_ROUTE_EXPORT;
}

static bool mserve_slot_holds(const mserve_slot *slot, drv_patience patience) {
    if (mserve_slot_rests(slot)) return false;
    if (slot->phase == MSERVE_READING) return patience < DRV_WAITS_FOR_NO_REQUEST;
    if (!mserve_is_kept(slot)) return patience < DRV_WAITS_FOR_NO_ANSWER;
    return slot->phase == MSERVE_ASKING || patience < DRV_WAITS_FOR_NO_UPLOAD;
}

bool mserve_calm(const void *self, drv_patience patience) {
    const mserve *driver = self;
    upload_sent record;
    if (driver == NULL || driver->config.host == NULL) return true;
    if (mserve_holds_a_row(driver, patience) || mbook_permit_ended(&driver->permits, &record) != MBOOK_NONE) return false;
    for (uint32_t index = 0; index < MSERVE_CONNECTIONS; index++) {
        if (mserve_slot_holds(&driver->slots[index], patience)) return false;
    }
    return true;
}

void mserve_give_way(void *self, drv_patience patience) {
    mserve *driver = self;
    if (driver == NULL || driver->config.host == NULL) return;
    for (uint32_t index = 0; index < MSERVE_CONNECTIONS; index++) {
        const mserve_slot *slot = &driver->slots[index];
        if (!mserve_slot_rests(slot) && !mserve_slot_holds(slot, patience)) mserve_close(driver, index);
    }
    for (uint32_t row = 0; patience >= DRV_WAITS_FOR_NO_UPLOAD && row < MBOOK_UPLOADS; row++) {
        if (driver->uploads.rows[row].stage == MBOOK_STAGE_TAKING) mserve_upload_tell(driver, row, UPLOAD_PUT_CUT);
    }
}

bool mserve_rests(const void *self) {
    return mserve_calm(self, DRV_WAITS);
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
