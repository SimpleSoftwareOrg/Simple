#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/https/src/https_internal.h"

enum { HTTPS_HEADER_DENY_COUNT = 14 };

static const char *const HTTPS_HEADER_DENY_NAMES[HTTPS_HEADER_DENY_COUNT] = {
    "host", "content-length", "transfer-encoding", "connection", "authorization", "cookie",
    "proxy-authorization", "upgrade", "te", "trailer", "expect", "content-type", "accept", "user-agent"
};

static unsigned char https_header_lower(unsigned char byte) {
    unsigned char lower = byte;
    if (byte >= 'A' && byte <= 'Z') lower = byte + 0x20u;
    return lower;
}

static bool https_header_equals_lower(core_str_t name, const char *lower) {
    size_t len = strlen(lower);
    if (name.len != len) return false;
    for (size_t index = 0; index < len; index++) {
        if (https_header_lower((unsigned char)name.ptr[index]) != (unsigned char)lower[index]) return false;
    }
    return true;
}

static bool https_header_same_name(core_str_t left, core_str_t right) {
    if (left.len != right.len) return false;
    for (size_t index = 0; index < left.len; index++) {
        if (https_header_lower((unsigned char)left.ptr[index]) != https_header_lower((unsigned char)right.ptr[index])) return false;
    }
    return true;
}

static bool https_header_name_byte_ok(unsigned char byte) {
    if ((byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z')) return true;
    return (byte >= '0' && byte <= '9') || byte == '-';
}

static bool https_header_name_ok(core_str_t name) {
    if (name.ptr == NULL || name.len < 1u || name.len > OUTCALL_HEADER_NAME_MAX) return false;
    for (size_t index = 0; index < name.len; index++) {
        if (!https_header_name_byte_ok((unsigned char)name.ptr[index])) return false;
    }
    return true;
}

static bool https_header_denied(core_str_t name) {
    for (size_t index = 0; index < HTTPS_HEADER_DENY_COUNT; index++) {
        if (https_header_equals_lower(name, HTTPS_HEADER_DENY_NAMES[index])) return true;
    }
    return false;
}

bool https_header_value_ok(core_str_t value) {
    if (value.ptr == NULL && value.len > 0) return false;
    if (value.len > OUTCALL_HEADER_VALUE_MAX) return false;
    for (size_t index = 0; index < value.len; index++) {
        unsigned char byte = (unsigned char)value.ptr[index];
        if (byte < 0x20u || byte > 0x7Eu) return false;
    }
    return true;
}

static bool https_header_unused_ok(const https_request *request, uint8_t index) {
    return request->header_secret[index] == OUTCALL_HEADER_LITERAL && request->header_name_bytes[index] == 0 &&
           request->header_value_bytes[index] == 0;
}

static https_header_rc https_header_check_template(core_str_t value) {
    if (value.ptr == NULL || value.len == 0 || value.len > OUTCALL_HEADER_TEMPLATE_MAX) {
        return HTTPS_HEADER_BAD_TEMPLATE;
    }
    return cred_check(value) == CRED_OK ? HTTPS_HEADER_OK : HTTPS_HEADER_BAD_TEMPLATE;
}

static https_header_rc https_header_check_one(const https_request *request, uint8_t index) {
    core_str_t name = https_request_header_name(request, index);
    core_str_t value = https_request_header_value(request, index);
    if (request->header_secret[index] > OUTCALL_HEADER_KIND_MAX) return HTTPS_HEADER_BAD_VALUE;
    if (!https_header_name_ok(name)) return HTTPS_HEADER_BAD_NAME;
    if (https_header_denied(name)) return HTTPS_HEADER_DENIED;
    for (uint8_t earlier = 0; earlier < index; earlier++) {
        if (https_header_same_name(name, https_request_header_name(request, earlier))) return HTTPS_HEADER_DUPLICATE;
    }
    if (request->header_secret[index] == OUTCALL_HEADER_LITERAL) {
        return https_header_value_ok(value) ? HTTPS_HEADER_OK : HTTPS_HEADER_BAD_VALUE;
    }
    return https_header_check_template(value);
}

https_header_rc https_headers_validate(const https_request *request) {
    if (request->mode != HTTPS_REQUEST_HEADERS) return HTTPS_HEADER_OK;
    if (request->header_count > OUTCALL_HEADER_COUNT_MAX) return HTTPS_HEADER_BAD_COUNT;
    for (uint8_t index = 0; index < OUTCALL_HEADER_COUNT_MAX; index++) {
        if (index >= request->header_count) {
            if (!https_header_unused_ok(request, index)) return HTTPS_HEADER_BAD_VALUE;
            continue;
        }
        https_header_rc code = https_header_check_one(request, index);
        if (code != HTTPS_HEADER_OK) return code;
    }
    return HTTPS_HEADER_OK;
}

static cred_rc https_headers_fill_one(https_fill_job *job, const https_request *request, uint8_t index,
                                       https_filled *filled) {
    size_t output = HTTPS_OUTPUTS + (size_t)index;
    if (request->header_secret[index] == OUTCALL_HEADER_LITERAL) {
        filled->outputs[output] = https_request_header_value(request, index);
        return CRED_OK;
    }
    job->most = OUTCALL_HEADER_VALUE_MAX;
    cred_rc filled_rc = https_fill_one(job, https_request_header_value(request, index), output);
    if (filled_rc == CRED_NO_SECRET) {
        filled->header_rc = HTTPS_HEADER_NO_SECRET;
        return filled_rc;
    }
    if (filled_rc != CRED_OK || !https_header_value_ok(filled->outputs[output])) {
        filled->header_rc = HTTPS_HEADER_SECRET_VALUE;
    }
    return CRED_OK;
}

cred_rc https_headers_fill(https_fill_job *job, const https_request *request, https_filled *filled) {
    if (request->mode != HTTPS_REQUEST_HEADERS) return CRED_OK;
    for (uint8_t index = 0; index < request->header_count && index < HTTPS_HEADERS; index++) {
        cred_rc filled_rc = https_headers_fill_one(job, request, index, filled);
        if (filled_rc != CRED_OK || filled->header_rc != HTTPS_HEADER_OK) return filled_rc;
    }
    return CRED_OK;
}
