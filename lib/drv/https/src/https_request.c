#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/https/src/https_internal.h"

static core_str_t part_at(const unsigned char *bytes, uint64_t *offset, uint64_t len) {
    core_str_t part = {.ptr = len > 0 ? (const char *)bytes + *offset : NULL, .len = (size_t)len};
    *offset += len;
    return part;
}

static bool fixed_valid(const outcall_request *fixed) {
    if (fixed->method_bytes == 0 || fixed->method_bytes > OUTCALL_METHOD_MAX) return false;
    return fixed->host_bytes > 0 && fixed->host_bytes <= OUTCALL_HOST_MAX;
}

static uint64_t tail_bytes(const outcall_request *fixed) {
    uint64_t sum = (uint64_t)fixed->method_bytes + fixed->host_bytes + fixed->path_bytes + fixed->type_bytes;
    return sum + fixed->auth_bytes + fixed->capture_bytes + fixed->body_bytes;
}

static uint64_t fill_parts(const unsigned char *bytes, uint64_t offset, https_request *request) {
    request->method = part_at(bytes, &offset, request->fixed.method_bytes);
    request->host = part_at(bytes, &offset, request->fixed.host_bytes);
    request->path = part_at(bytes, &offset, request->fixed.path_bytes);
    request->type = part_at(bytes, &offset, request->fixed.type_bytes);
    request->auth = part_at(bytes, &offset, request->fixed.auth_bytes);
    request->capture = part_at(bytes, &offset, request->fixed.capture_bytes);
    request->body = part_at(bytes, &offset, request->fixed.body_bytes);
    return offset;
}

bool https_request_read(const unsigned char *bytes, uint32_t len, https_request *request) {
    memset(request, 0, sizeof *request);
    if (bytes == NULL || len < OUTCALL_REQUEST_BYTES || len > HTTPS_REQUEST_MAX) return false;
    memcpy(&request->fixed, bytes, sizeof request->fixed);
    if (!fixed_valid(&request->fixed) || tail_bytes(&request->fixed) != (uint64_t)len - OUTCALL_REQUEST_BYTES) return false;
    (void)fill_parts(bytes, OUTCALL_REQUEST_BYTES, request);
    return true;
}

bool https_blob_request_read(const unsigned char *bytes, uint32_t len, https_request *request) {
    memset(request, 0, sizeof *request);
    request->mode = HTTPS_REQUEST_BLOBS;
    if (bytes == NULL || len < OUTCALL_REQUEST_BLOBS_BYTES || len > HTTPS_REQUEST_MAX) return false;
    memcpy(&request->fixed, bytes, offsetof(outcall_request, reserved));
    if (!fixed_valid(&request->fixed) || tail_bytes(&request->fixed) != (uint64_t)len - OUTCALL_REQUEST_BLOBS_BYTES) {
        return false;
    }
    request->raw = bytes;
    (void)fill_parts(bytes, OUTCALL_REQUEST_BLOBS_BYTES, request);
    return true;
}

static uint64_t header_base_bytes(const outcall_request_headers *fixed) {
    uint64_t sum = (uint64_t)fixed->method_bytes + fixed->host_bytes + fixed->path_bytes + fixed->type_bytes;
    return sum + fixed->auth_bytes + fixed->capture_bytes + fixed->body_bytes;
}

static uint64_t header_extra_bytes(const outcall_request_headers *fixed) {
    uint64_t sum = (uint64_t)fixed->header_name_bytes_1 + fixed->header_name_bytes_2;
    sum += (uint64_t)fixed->header_name_bytes_3 + fixed->header_name_bytes_4;
    sum += (uint64_t)fixed->header_value_bytes_1 + fixed->header_value_bytes_2;
    return sum + fixed->header_value_bytes_3 + fixed->header_value_bytes_4;
}

static bool header_reserved_zero(const outcall_request_headers *fixed) {
    for (size_t index = 0; index < OUTCALL_REQUEST_HEADERS_RESERVED_BYTES; index++) {
        if (fixed->reserved[index] != 0) return false;
    }
    return true;
}

core_str_t https_request_header_name(const https_request *request, uint8_t index) {
    if (index >= HTTPS_HEADERS) return (core_str_t){NULL, 0};
    return (core_str_t){.ptr = request->header_name_bytes[index] > 0 ? (const char *)request->raw + request->header_name_at[index] : NULL,
                        .len = request->header_name_bytes[index]};
}

core_str_t https_request_header_value(const https_request *request, uint8_t index) {
    if (index >= HTTPS_HEADERS) return (core_str_t){NULL, 0};
    return (core_str_t){.ptr = request->header_value_bytes[index] > 0 ? (const char *)request->raw + request->header_value_at[index] : NULL,
                        .len = request->header_value_bytes[index]};
}

static bool header_offset_store(uint16_t *into, uint64_t offset) {
    if (offset > UINT16_MAX) return false;
    memcpy(into, &offset, sizeof *into);
    return true;
}

static bool header_parts(const unsigned char *bytes, uint64_t offset, const outcall_request_headers *fixed,
                         https_request *request) {
    const uint8_t name_bytes[HTTPS_HEADERS] = {fixed->header_name_bytes_1, fixed->header_name_bytes_2,
                                               fixed->header_name_bytes_3, fixed->header_name_bytes_4};
    const uint16_t value_bytes[HTTPS_HEADERS] = {fixed->header_value_bytes_1, fixed->header_value_bytes_2,
                                                 fixed->header_value_bytes_3, fixed->header_value_bytes_4};
    offset = fill_parts(bytes, offset, request);
    memcpy(request->header_name_bytes, name_bytes, sizeof name_bytes);
    memcpy(request->header_value_bytes, value_bytes, sizeof value_bytes);
    for (uint8_t index = 0; index < HTTPS_HEADERS; index++) {
        if (!header_offset_store(&request->header_name_at[index], offset)) return false;
        offset += request->header_name_bytes[index];
    }
    for (uint8_t index = 0; index < HTTPS_HEADERS; index++) {
        if (!header_offset_store(&request->header_value_at[index], offset)) return false;
        offset += request->header_value_bytes[index];
    }
    return true;
}

static bool header_fixed_read(const unsigned char *bytes, uint32_t len, outcall_request_headers *fixed,
                              https_request *request) {
    if (bytes == NULL || len < OUTCALL_REQUEST_HEADERS_BYTES || len > HTTPS_REQUEST_MAX) return false;
    memcpy(fixed, bytes, sizeof *fixed);
    memcpy(&request->fixed, bytes, offsetof(outcall_request, reserved));
    if (!fixed_valid(&request->fixed) || !header_reserved_zero(fixed)) return false;
    request->raw = bytes;
    request->header_count = fixed->header_count;
    memcpy(request->header_secret, fixed->header_secret, sizeof request->header_secret);
    return true;
}

bool https_request_headers_read(const unsigned char *bytes, uint32_t len, https_request *request) {
    outcall_request_headers fixed;
    size_t tail_len;
    memset(request, 0, sizeof *request);
    request->mode = HTTPS_REQUEST_HEADERS;
    if (!header_fixed_read(bytes, len, &fixed, request)) return false;
    tail_len = (size_t)len - OUTCALL_REQUEST_HEADERS_BYTES;
    if (fixed.header_count > OUTCALL_HEADER_COUNT_MAX) {
        if (header_base_bytes(&fixed) > tail_len) return false;
        (void)fill_parts(bytes, OUTCALL_REQUEST_HEADERS_BYTES, request);
        return true;
    }
    if (header_base_bytes(&fixed) + header_extra_bytes(&fixed) != tail_len) return false;
    return header_parts(bytes, OUTCALL_REQUEST_HEADERS_BYTES, &fixed, request);
}

uint32_t https_budget_ms(uint32_t budget_ms) {
    if (budget_ms == 0) return HTTPS_BUDGET_DEFAULT_MS;
    return budget_ms > HTTPS_BUDGET_MAX_MS ? HTTPS_BUDGET_MAX_MS : budget_ms;
}

size_t https_capacity(const outcall_request *fixed) {
    if (fixed->to_blob != 0 || fixed->answer_max >= HTTPS_BODY_MAX) return HTTPS_BODY_MAX;
    return fixed->answer_max > HTTPS_INLINE_MAX ? fixed->answer_max : HTTPS_INLINE_MAX;
}
