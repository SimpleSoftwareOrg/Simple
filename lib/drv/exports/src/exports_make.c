#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/exports/src/exports_internal.h"

enum { STAGED_AS = 1, STAGED_PARTS = 1 };

static uint8_t outcome_of(media_outcome outcome) {
    if (outcome == MEDIA_OK) return EXPORT_OK;
    if (outcome == MEDIA_FULL) return EXPORT_FULL;
    return outcome == MEDIA_NO_ROOM ? EXPORT_NO_ROOM : EXPORT_DISK;
}

static media_outcome keep_after(exports *driver, media_outcome outcome) {
    media_store *store = driver->config.store;
    if (outcome != MEDIA_OK && (driver->stored.added & 1u) != 0) exports_remove(driver, driver->stored.parts[0]);
    media_release(store, STAGED_AS);
    if (outcome != MEDIA_OK && store->uncounted) {
        exports_sweep_owe(driver);
    } else if (media_sweep(store, NULL, 0) != MEDIA_OK) {
        store->uncounted = true;
        exports_sweep_owe(driver);
    }
    return outcome;
}

static media_outcome keep(exports *driver, uint32_t len) {
    media_store *store = driver->config.store;
    media_finish finish = {.upload = STAGED_AS, .count = STAGED_PARTS};
    media_outcome outcome;
    memset(&driver->stored, 0, sizeof driver->stored);
    outcome = media_admit(store, STAGED_AS, len);
    if (outcome != MEDIA_OK) return outcome;
    outcome = media_part_write(store, (media_part_id){.upload = STAGED_AS, .part = 0}, driver->text, len);
    if (outcome == MEDIA_OK) outcome = media_finish_begin(store, &finish, &driver->stored);
    while (outcome == MEDIA_OK && !media_finish_ended(&finish)) outcome = media_finish_step(store, &finish, &driver->stored);
    if (outcome == MEDIA_OK && !driver->stored.staging_left) return MEDIA_OK;
    return keep_after(driver, outcome);
}

static uint8_t make(exports *driver, const export_write *write, uint32_t *len) {
    const exports_source *source = &driver->config.source;
    exports_ask ask = {.case_id = write->case_id, .editor = write->editor};
    exports_text text = {.bytes = driver->text, .capacity = EXPORT_BYTES_LIMIT, .len = 0};
    uint8_t outcome = exports_writable(driver) ? source->ops->make(source->context, &ask, &text) : EXPORT_DISK;
    if (outcome > EXPORT_DISK) return EXPORT_DISK;
    if (outcome != EXPORT_OK) return outcome;
    if (text.len == 0) return EXPORT_DISK;
    if (text.len > text.capacity) return EXPORT_TOO_BIG;
    *len = text.len;
    return outcome_of(keep(driver, text.len));
}

static void take_write(exports *driver, const evhost_delivery *delivery) {
    export_write write;
    export_written record;
    uint32_t len = 0;
    if (delivery->head.len != EXPORT_WRITE_BYTES || exports_full(driver)) return;
    memcpy(&write, delivery->payload, sizeof write);
    if (write.starts != evhost_starts(driver->config.host)) return;
    memset(&record, 0, sizeof record);
    record.starts = write.starts;
    record.stream = write.stream;
    record.outcome = make(driver, &write, &len);
    if (record.outcome == EXPORT_OK) {
        record.bytes = len;
        memcpy(record.hash, driver->stored.parts[0], sizeof record.hash);
        exports_keep(driver, record.hash);
    }
    memset(driver->text, 0, sizeof driver->text);
    exports_answer(driver, &record);
}

static void take_drop(exports *driver, const evhost_delivery *delivery) {
    export_drop drop;
    if (delivery->head.len != EXPORT_DROP_BYTES) return;
    memcpy(&drop, delivery->payload, sizeof drop);
    if (drop.starts != evhost_starts(driver->config.host)) return;
    if (driver->usable) exports_remove(driver, drop.hash);
}

bool exports_take(void *self, const evhost_delivery *delivery) {
    exports *driver = self;
    if (driver == NULL || delivery == NULL || !driver->ready) return true;
    if (delivery->again || delivery->payload == NULL || delivery->system != driver->config.kinds.system) return true;
    if (delivery->head.kind == driver->config.kinds.write_kind) take_write(driver, delivery);
    if (delivery->head.kind == driver->config.kinds.drop_kind) take_drop(driver, delivery);
    return true;
}
