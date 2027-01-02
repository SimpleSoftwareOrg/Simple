#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/https/src/https_internal.h"

static uint64_t now_ms(const https *driver) {
    return driver->config.mono.ops->now_ms(driver->config.mono.ctx);
}

static bool start_by_passed(const https *driver, const https_slot *slot) {
    uint32_t waited = core_low_u32(now_ms(driver) - slot->used);
    return waited >= HTTPS_START_BY_MS;
}

static bool wall_unsynced(const https *driver) {
    ports_wall_time_t wall;
    return driver->config.wall.ops->now_utc(driver->config.wall.ctx, &wall) != PORTS_WALL_OK;
}

static void fail_fill(https_call *call, https_filled *filled, cred_rc filled_rc) {
    https *driver = call->driver;
    bool header_failed = filled->header_rc != HTTPS_HEADER_OK;
    bool header_bad = header_failed && filled->header_rc != HTTPS_HEADER_NO_SECRET;
    bool blob_failed = filled->blob_rc != HTTPS_BLOB_OK;
    uint8_t outcome = header_bad ? HTTPS_BAD_HEADER : blob_failed ? HTTPS_BAD_BLOB : https_store_outcome(filled->store_rc);
    https_wipe(driver->work, sizeof driver->work);
    https_wipe(driver->answer, filled->body_len);
    https_wipe(&driver->index, sizeof driver->index);
    if (header_failed) https_line_headers(driver, call->request.host, filled->header_rc);
    else if (blob_failed) https_line_blob(driver, call->request.host, filled->blob_rc);
    else https_line_fill(driver, call->request.host, filled, filled_rc);
    if (filled->store_rc != KEYSTORE_OK) https_line_store(driver, call->request.host, filled);
    https_wipe(filled, sizeof *filled);
    https_push_fixed(call, outcome);
}

static bool fill_and_exchange(https_call *call) {
    https *driver = call->driver;
    https_filled filled;
    cred_rc filled_rc = https_fill(driver, &call->request, &filled);
    bool exchanged = false;
    if (filled_rc != CRED_OK || filled.blob_rc != HTTPS_BLOB_OK || filled.header_rc != HTTPS_HEADER_OK) {
        fail_fill(call, &filled, filled_rc);
    } else {
        https_exchange_once(call, &filled);
        https_wipe(&filled, sizeof filled);
        https_wipe(&driver->index, sizeof driver->index);
        exchanged = true;
    }
    if (driver->used_count > 0) https_used_wipe(driver);
    return exchanged;
}

static uint8_t slot_mode(const https_slot *slot) {
    uint16_t flags = slot->reserved[HTTPS_BLOB_FLAG_FIELD];
    if ((flags & HTTPS_HEADER_FLAG) != 0) return HTTPS_REQUEST_HEADERS;
    return (flags & HTTPS_BLOB_FLAG) != 0 ? HTTPS_REQUEST_BLOBS : HTTPS_REQUEST_PLAIN;
}

static bool read_slot_request(const https_slot *slot, https_request *request) {
    uint8_t mode = slot_mode(slot);
    if (mode == HTTPS_REQUEST_HEADERS) return https_request_headers_read(slot->bytes, slot->len, request);
    if (mode == HTTPS_REQUEST_BLOBS) return https_blob_request_read(slot->bytes, slot->len, request);
    return https_request_read(slot->bytes, slot->len, request);
}

__attribute__((noinline)) static bool transport_has(const https_transport *transport, const https_request *request) {
    const https_wire wire = {.method = request->method, .host = request->host, .path = request->path, .content_type = request->type,
                             .authorization = request->auth, .body = request->body};
    return transport->ops->at_hand(transport->context, &wire);
}

bool https_at_hand(const https *driver, const https_slot *slot) {
    const https_transport *transport = &driver->config.transport;
    https_request request;
    if (transport->ops == NULL || transport->ops->at_hand == NULL || slot->len == 0 || slot_mode(slot) != HTTPS_REQUEST_PLAIN) return false;
    return https_request_read(slot->bytes, slot->len, &request) && transport_has(transport, &request);
}

static void refuse_header(https_call *call, https_header_rc code) {
    https *driver = call->driver;
    https_wipe(driver->work, sizeof driver->work);
    https_wipe(&driver->index, sizeof driver->index);
    https_line_headers(driver, call->request.host, code);
    https_push_fixed(call, HTTPS_BAD_HEADER);
}

static bool headers_accepted(https_call *call) {
    if (call->request.mode != HTTPS_REQUEST_HEADERS) return true;
    https_header_rc header_rc = https_headers_validate(&call->request);
    if (header_rc == HTTPS_HEADER_OK) return true;
    refuse_header(call, header_rc);
    return false;
}

static bool request_accepted(https_call *call, https_slot *slot) {
    https *driver = call->driver;
    if (!read_slot_request(slot, &call->request)) {
        call->request.mode = slot_mode(slot);
        https_line_malformed(driver, slot->system);
        memcpy(&call->request.fixed, slot->bytes, offsetof(outcall_request, reserved));
        https_push_fixed(call, HTTPS_NO_SECRET);
        return false;
    }
    if (!headers_accepted(call)) return false;
    if (start_by_passed(driver, slot) || wall_unsynced(driver)) {
        https_push_fixed(call, HTTPS_TIMEOUT);
        return false;
    }
    return true;
}

bool https_serve(https *driver, https_slot *slot) {
    https_call call;
    memset(&call, 0, sizeof call);
    call.driver = driver;
    call.slot = slot;
    call.row = core_at_most_u8(slot->reserved[HTTPS_ROW_FIELD], UINT8_MAX);
    if (!request_accepted(&call, slot)) return false;
    return fill_and_exchange(&call);
}
