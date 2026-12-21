#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/hookserve/src/hookserve_internal.h"

static void hookserve_rate_prune(hookserve_rate_t *rate, uint64_t now) {
    while (rate->count > 0) {
        uint64_t stamp = rate->stamps[rate->first];
        if (now >= stamp && now - stamp < HOOKSERVE_LIMIT_WINDOW_MS) break;
        rate->first = (rate->first + 1u) % HOOKSERVE_LIMIT_BODIES;
        rate->count--;
    }
}

static bool hookserve_rate_ready(hookserve *driver, uint8_t product, uint64_t now) {
    hookserve_rate_t *rate = &driver->rates[product - 1u];
    hookserve_rate_prune(rate, now);
    return rate->count < HOOKSERVE_LIMIT_BODIES;
}

static void hookserve_rate_note(hookserve_rate_t *rate, uint64_t now) {
    uint32_t tail = (rate->first + rate->count) % HOOKSERVE_LIMIT_BODIES;
    rate->stamps[tail] = now;
    rate->count++;
}

static bool hookserve_narrow_u32(size_t value, uint32_t *out) {
    if (value > UINT32_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static bool hookserve_arrival(const hookserve *driver, int64_t *seconds) {
    ports_wall_time_t now = {0, 0};
    ports_wall_err_t status = driver->config.wall.ops->now_utc(driver->config.wall.ctx, &now);
    if (status != PORTS_WALL_OK) return false;
    *seconds = now.sec;
    return true;
}

static bool hookserve_put_blob(hookserve *driver, uint32_t index) {
    hookserve_slot_t *slot = &driver->slots[index];
    blobs_put_request put = {.system = driver->config.system, .kind = driver->config.blob_kind,
                             .source = IO_SOURCE_DRIVER, .stream = slot->conn, .bytes = slot->body,
                             .len = slot->received};
    return blobs_put(driver->config.blob_store, &put, slot->hash);
}

static evhost_rc hookserve_push_event(hookserve *driver, const hooks_received *record) {
    evhost_input input = {.system = driver->config.system, .kind = driver->config.received_kind,
                          .len = HOOKS_RECEIVED_BYTES, .payload = record};
    return evhost_push(driver->config.host, &input);
}

static void hookserve_push_stored(hookserve *driver, uint32_t index, uint8_t product, int64_t arrived) {
    hookserve_slot_t *slot = &driver->slots[index];
    hooks_received record;
    uint32_t byte_count = 0;
    if (!hookserve_narrow_u32(slot->received, &byte_count)) {
        hookserve_refuse_with(driver, index, HOOKS_STATUS_UNAVAILABLE, product);
        return;
    }
    memset(&record, 0, sizeof record);
    memcpy(record.blob_hash, slot->hash, HOOKS_RECEIVED_HASH_BYTES);
    record.arrived_utc = arrived;
    record.byte_count = byte_count;
    record.product = product;
    if (hookserve_push_event(driver, &record) != EVHOST_OK) {
        hookserve_refuse_with(driver, index, HOOKS_STATUS_UNAVAILABLE, product);
        return;
    }
    hookserve_answer_stored(driver, index);
    hookserve_note_result(driver, product, HOOKS_RESULT_ACCEPTED);
}

static bool hookserve_store_prepare(hookserve *driver, uint32_t index, uint8_t product, uint64_t now) {
    if (!hookserve_rate_ready(driver, product, now)) {
        hookserve_refuse_limited(driver, index, product);
        return false;
    }
    if (!hookserve_put_blob(driver, index)) {
        hookserve_refuse_with(driver, index, HOOKS_STATUS_UNAVAILABLE, product);
        return false;
    }
    hookserve_rate_note(&driver->rates[product - 1u], now);
    return true;
}

void hookserve_store_body(hookserve *driver, uint32_t index, uint8_t product) {
    int64_t arrived = 0;
    uint64_t now = hookserve_now(driver);
    if (product < HOOKS_PRODUCT_PAGE || product > HOOKS_PRODUCT_INSTAGRAM) {
        hookserve_refuse_with(driver, index, HOOKS_STATUS_INTERNAL, HOOKS_PRODUCT_NONE);
        return;
    }
    if (!hookserve_store_prepare(driver, index, product, now)) return;
    if (!hookserve_arrival(driver, &arrived)) {
        hookserve_refuse_with(driver, index, HOOKS_STATUS_UNAVAILABLE, product);
        return;
    }
    hookserve_push_stored(driver, index, product, arrived);
}
