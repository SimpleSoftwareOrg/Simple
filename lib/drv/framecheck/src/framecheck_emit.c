#include <string.h>

#include "lib/drv/framecheck/src/framecheck_internal.h"

drv_push_rc framecheck_push_entry(framecheck *driver, const framecheck_pending *entry) {
    evhost_input input = {
        .system = driver->config.kinds.system,
        .kind = entry->kind,
        .len = entry->len,
        .payload = entry->payload,
    };
    return drv_inlet_push(&driver->inlet, &input);
}

void framecheck_answers_flush(framecheck *driver) {
    if (drv_inlet_retry(&driver->inlet) != DRV_PUSHED) {
        return;
    }
    while (driver->pending_count > 0u && !drv_inlet_holding(&driver->inlet)) {
        framecheck_pending entry = driver->pending[driver->pending_first % FRAMECHECK_PENDING_MAX];
        driver->pending_first = (driver->pending_first + 1u) % FRAMECHECK_PENDING_MAX;
        driver->pending_count--;
        if (framecheck_push_entry(driver, &entry) == DRV_STOPPED) {
            return;
        }
    }
}

static void framecheck_record_drop(framecheck *driver) {
    if (driver->dropped_answers < UINT64_MAX) {
        driver->dropped_answers++;
    }
}

void framecheck_emit_done(framecheck *driver, const framecheck_done *record) {
    framecheck_pending entry;
    memset(&entry, 0, sizeof entry);
    entry.kind = driver->config.kinds.done_kind;
    entry.len = FRAMECHECK_DONE_BYTES;
    memcpy(entry.payload, record, sizeof *record);
    framecheck_answers_flush(driver);
    if (driver->pending_count == 0u && !drv_inlet_holding(&driver->inlet)) {
        (void)framecheck_push_entry(driver, &entry);
        return;
    }
    if (driver->pending_count >= FRAMECHECK_PENDING_MAX) {
        framecheck_record_drop(driver);
        return;
    }
    driver->pending[(driver->pending_first + driver->pending_count) % FRAMECHECK_PENDING_MAX] = entry;
    driver->pending_count++;
}
