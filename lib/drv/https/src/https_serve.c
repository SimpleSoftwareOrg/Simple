#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/https/src/https_internal.h"

static uint64_t now_ms(const https *driver) {
    return driver->config.mono.ops->now_ms(driver->config.mono.ctx);
}

static bool start_by_passed(const https *driver, const https_slot *slot) {
    uint32_t waited = (uint32_t)now_ms(driver) - slot->used;
    return waited >= HTTPS_START_BY_MS;
}

static bool wall_unsynced(const https *driver) {
    ports_wall_time_t wall;
    return driver->config.wall.ops->now_utc(driver->config.wall.ctx, &wall) != PORTS_WALL_OK;
}

static void fail_fill(https_call *call, https_filled *filled, cred_rc filled_rc) {
    https *driver = call->driver;
    bool blob_failed = filled->blob_rc != HTTPS_BLOB_OK;
    https_wipe(driver->work, sizeof driver->work);
    https_wipe(driver->answer, filled->body_len);
    https_wipe(&driver->index, sizeof driver->index);
    if (blob_failed) https_line_blob(driver, call->request.host, filled->blob_rc);
    else https_line_fill(driver, call->request.host, filled, filled_rc);
    https_wipe(filled, sizeof *filled);
    (void)https_push_fixed(call, blob_failed ? HTTPS_BAD_BLOB : HTTPS_NO_SECRET);
}

static void fill_and_exchange(https_call *call) {
    https *driver = call->driver;
    https_filled filled;
    cred_rc filled_rc = https_fill(driver, &call->request, &filled);
    if (filled_rc != CRED_OK || filled.blob_rc != HTTPS_BLOB_OK) {
        fail_fill(call, &filled, filled_rc);
        return;
    }
    https_exchange_once(call, &filled);
    https_wipe(&filled, sizeof filled);
    https_wipe(&driver->index, sizeof driver->index);
}

static bool read_slot_request(const https_slot *slot, https_request *request) {
    if (slot->reserved[HTTPS_BLOB_FLAG_FIELD] != 0) return https_blob_request_read(slot->bytes, slot->len, request);
    return https_request_read(slot->bytes, slot->len, request);
}

void https_serve(https *driver, https_slot *slot) {
    https_call call;
    memset(&call, 0, sizeof call);
    call.driver = driver;
    call.slot = slot;
    call.row = (uint8_t)slot->reserved[HTTPS_ROW_FIELD];
    if (!read_slot_request(slot, &call.request)) {
        call.request.blob_request = slot->reserved[HTTPS_BLOB_FLAG_FIELD] != 0;
        https_line_malformed(driver, slot->system);
        memcpy(&call.request.fixed, slot->bytes, offsetof(outcall_request, reserved));
        (void)https_push_fixed(&call, HTTPS_NO_SECRET);
        return;
    }
    if (start_by_passed(driver, slot) || wall_unsynced(driver)) {
        (void)https_push_fixed(&call, HTTPS_TIMEOUT);
        return;
    }
    fill_and_exchange(&call);
}
