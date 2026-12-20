#include <string.h>

#include "lib/drv/guestmon/src/guestmon_internal.h"

static drv_push_rc guestmon_push_entry(guestmon *driver, const guestmon_pending *entry) {
    evhost_input input = {
        .system = driver->config.kinds.system,
        .kind = entry->kind,
        .len = entry->len,
        .payload = entry->payload,
    };
    return drv_inlet_push(&driver->inlet, &input);
}

void guestmon_answers_flush(guestmon *driver) {
    if (drv_inlet_retry(&driver->inlet) != DRV_PUSHED) {
        return;
    }
    while (driver->pending_count > 0u && !drv_inlet_holding(&driver->inlet)) {
        guestmon_pending entry = driver->pending[driver->pending_first % GUESTMON_PENDING_MAX];
        driver->pending_first = (driver->pending_first + 1u) % GUESTMON_PENDING_MAX;
        driver->pending_count--;
        if (guestmon_push_entry(driver, &entry) == DRV_STOPPED) {
            return;
        }
    }
}

static void guestmon_emit(guestmon *driver, uint16_t kind, const void *payload, uint16_t len) {
    guestmon_pending entry;
    memset(&entry, 0, sizeof entry);
    entry.kind = kind;
    entry.len = len;
    if (len > 0u && len <= GUESTMON_RESULT_MAX_BYTES) {
        memcpy(entry.payload, payload, len);
    }
    guestmon_answers_flush(driver);
    if (driver->pending_count == 0u && !drv_inlet_holding(&driver->inlet)) {
        (void)guestmon_push_entry(driver, &entry);
        return;
    }
    if (driver->pending_count >= GUESTMON_PENDING_MAX) {
        guestmon_sat_inc(&driver->counts.dropped_answers);
        return;
    }
    driver->pending[(driver->pending_first + driver->pending_count) % GUESTMON_PENDING_MAX] = entry;
    driver->pending_count++;
}

void guestmon_push_done(guestmon *driver, uint64_t request_num, uint64_t cmd_id) {
    guestmon_done record = {.request_num = request_num, .cmd_id = cmd_id};
    guestmon_emit(driver, driver->config.kinds.done_kind, &record, GUESTMON_DONE_BYTES);
}

void guestmon_push_shot_done(guestmon *driver, const guestmon_shot_done *record) {
    guestmon_emit(driver, driver->config.kinds.shot_done_kind, record, GUESTMON_SHOT_DONE_BYTES);
}

void guestmon_push_failed(guestmon *driver, uint64_t request_num, uint64_t cmd_id, uint8_t reason) {
    guestmon_failed record;
    memset(&record, 0, sizeof record);
    record.request_num = request_num;
    record.cmd_id = cmd_id;
    record.reason = reason;
    guestmon_emit(driver, driver->config.kinds.failed_kind, &record, GUESTMON_FAILED_BYTES);
}

void guestmon_push_up(guestmon *driver, uint64_t session_num) {
    guestmon_up record = {.session_num = session_num};
    guestmon_emit(driver, driver->config.kinds.up_kind, &record, GUESTMON_UP_BYTES);
}

void guestmon_push_down(guestmon *driver, uint64_t session_num, uint8_t reason) {
    guestmon_down record;
    memset(&record, 0, sizeof record);
    record.session_num = session_num;
    record.reason = reason;
    guestmon_emit(driver, driver->config.kinds.down_kind, &record, GUESTMON_DOWN_BYTES);
}

void guestmon_push_vm_event(guestmon *driver, uint64_t session_num, uint8_t kind) {
    guestmon_vm_event record;
    memset(&record, 0, sizeof record);
    record.session_num = session_num;
    record.kind = kind;
    guestmon_emit(driver, driver->config.kinds.vm_event_kind, &record, GUESTMON_VM_EVENT_BYTES);
}
