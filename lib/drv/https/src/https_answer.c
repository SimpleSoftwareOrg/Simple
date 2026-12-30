#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/https/src/https_internal.h"

enum { HTTPS_STATUS_OK = 200 };

void https_answered(const https_call *call, uint8_t outcome, outcall_answered *fixed) {
    memset(fixed, 0, sizeof *fixed);
    fixed->go_seq = call->request.fixed.go_seq;
    fixed->outcome = outcome;
    fixed->exchanged = call->exchanged;
    fixed->status = call->status;
    fixed->retry_after_s = call->retry_after_s;
}

drv_push_rc https_push(https *driver, uint8_t row, const void *payload, uint32_t len) {
    evhost_input input = {.system = driver->config.kinds[row].system, .kind = driver->config.kinds[row].answered_kind,
                          .len = len, .payload = payload};
    return drv_inlet_push(&driver->inlet, &input);
}

drv_push_rc https_push_mode(const https_push_address *address, const void *payload, uint32_t len) {
    https *driver = address->driver;
    const https_kinds *entry = &driver->config.kinds[address->row];
    uint16_t kind = entry->answered_kind;
    if (address->mode == HTTPS_REQUEST_BLOBS) kind = entry->blob_answered_kind;
    if (address->mode == HTTPS_REQUEST_HEADERS) kind = entry->header_answered_kind;
    evhost_input input = {.system = entry->system, .kind = kind, .len = len, .payload = payload};
    return drv_inlet_push(&driver->inlet, &input);
}

drv_push_rc https_push_call(const https_call *call, const void *payload, uint32_t len) {
    https_push_address address = {.driver = call->driver, .row = call->row, .mode = call->request.mode};
    return https_push_mode(&address, payload, len);
}

drv_push_rc https_push_fixed(https_call *call, uint8_t outcome) {
    outcall_answered fixed;
    https_answered(call, outcome, &fixed);
    return https_push_call(call, &fixed, sizeof fixed);
}

void https_refuse(https_call *call, size_t body_len) {
    https_line_refused(call->driver, call->request.host, body_len);
    call->retry_after_s = 0;
    (void)https_push_fixed(call, HTTPS_BAD_ANSWER);
}

static void answer_inline(https_call *call, size_t body_len) {
    https *driver = call->driver;
    outcall_answered fixed;
    https_answered(call, HTTPS_ANSWERED, &fixed);
    if (!core_narrow_u32(body_len, &fixed.body_bytes)) {
        https_refuse(call, body_len);
        return;
    }
    memmove(driver->answer + sizeof fixed, driver->answer, body_len);
    memcpy(driver->answer, &fixed, sizeof fixed);
    (void)https_push_call(call, driver->answer, OUTCALL_ANSWERED_BYTES + fixed.body_bytes);
    https_wipe(driver->answer, sizeof fixed + body_len);
}

static size_t settled_len(const https_call *call, size_t body_len) {
    const https_kinds *row = &call->driver->config.kinds[call->row];
    size_t len;
    if (row->settle == NULL || call->status != HTTPS_STATUS_OK) return body_len;
    len = row->settle(call->driver->answer, body_len);
    return len < body_len ? len : body_len;
}

static void answer_blob(https_call *call, size_t given_len) {
    https *driver = call->driver;
    const https_kinds *row = &driver->config.kinds[call->row];
    size_t body_len = settled_len(call, given_len);
    blobs_put_request put = {.system = row->system, .kind = row->stored_kind, .source = IO_SOURCE_DRIVER,
                             .stream = call->request.fixed.go_seq, .bytes = driver->answer, .len = body_len};
    outcall_answered fixed;
    https_answered(call, HTTPS_ANSWERED, &fixed);
    if (!blobs_put(driver->config.blobs, &put, fixed.blob_hash)) {
        (void)https_push_fixed(call, HTTPS_NO_ROOM);
        return;
    }
    fixed.body_bytes = 0;
    fixed.in_blob = 1;
    (void)https_push_call(call, &fixed, sizeof fixed);
}

void https_answer(https_call *call, size_t body_len) {
    const outcall_request *fixed = &call->request.fixed;
    core_str_t body = {.ptr = (const char *)call->driver->answer, .len = body_len};
    if (fixed->capture_bytes > 0) {
        https_answer_captured(call, body_len);
        return;
    }
    if (https_index_finds(call->driver, body)) https_refuse(call, body_len);
    else if (fixed->to_blob == 0 && body_len <= HTTPS_INLINE_MAX) answer_inline(call, body_len);
    else if (fixed->to_blob != 0 || body_len <= fixed->answer_max) answer_blob(call, body_len);
    else (void)https_push_fixed(call, HTTPS_TOO_LARGE);
}
