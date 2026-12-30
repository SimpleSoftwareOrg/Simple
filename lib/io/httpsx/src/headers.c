#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/parse.h"
#include "lib/io/httpsx/src/internal.h"

enum { HTTPSX_DENY_COUNT = 14 };

static const char *const HTTPSX_DENY_NAMES[HTTPSX_DENY_COUNT] = {
    "host", "content-length", "transfer-encoding", "connection", "authorization", "cookie",
    "proxy-authorization", "upgrade", "te", "trailer", "expect", "content-type", "accept", "user-agent"
};

static bool httpsx_equals_lower(core_str_t name, const char *lower)
{
    size_t len = 0;
    while (lower[len] != '\0') {
        len++;
    }
    if (name.len != len) {
        return false;
    }
    for (size_t index = 0; index < len; index++) {
        if (core_ascii_lower(name.ptr[index]) != lower[index]) {
            return false;
        }
    }
    return true;
}

static bool httpsx_same_name(core_str_t left, core_str_t right)
{
    if (left.len != right.len) {
        return false;
    }
    for (size_t index = 0; index < left.len; index++) {
        if (core_ascii_lower(left.ptr[index]) != core_ascii_lower(right.ptr[index])) {
            return false;
        }
    }
    return true;
}

static bool httpsx_header_name_byte_ok(unsigned char byte)
{
    if ((byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z')) return true;
    return (byte >= '0' && byte <= '9') || byte == '-';
}

static bool httpsx_header_name_ok(core_str_t name)
{
    if (name.ptr == NULL || name.len < 1u || name.len > HTTPSX_HEADER_NAME_MAX) {
        return false;
    }
    for (size_t index = 0; index < name.len; index++) {
        if (!httpsx_header_name_byte_ok((unsigned char)name.ptr[index])) {
            return false;
        }
    }
    return true;
}

static bool httpsx_header_denied(core_str_t name)
{
    for (size_t index = 0; index < HTTPSX_DENY_COUNT; index++) {
        if (httpsx_equals_lower(name, HTTPSX_DENY_NAMES[index])) {
            return true;
        }
    }
    return false;
}

static bool httpsx_header_value_ok(core_str_t value)
{
    if (value.ptr == NULL && value.len > 0) {
        return false;
    }
    if (value.len > HTTPSX_HEADER_VALUE_MAX) {
        return false;
    }
    for (size_t index = 0; index < value.len; index++) {
        unsigned char byte = (unsigned char)value.ptr[index];
        if (byte != ' ' && !core_ascii_visible(byte)) {
            return false;
        }
    }
    return true;
}

static bool httpsx_header_pair_ok(const httpsx_extra_t *extra, uint8_t index)
{
    core_str_t name = extra->headers[index].name;
    if (!httpsx_header_name_ok(name) || httpsx_header_denied(name)) return false;
    if (!httpsx_header_value_ok(extra->headers[index].value)) return false;
    for (uint8_t earlier = 0; earlier < index; earlier++) {
        if (httpsx_same_name(name, extra->headers[earlier].name)) return false;
    }
    return true;
}

bool httpsx_headers_ok(const httpsx_extra_t *extra)
{
    if (extra == NULL) return true;
    if (extra->count > HTTPSX_HEADERS) return false;
    for (uint8_t index = 0; index < extra->count; index++) {
        if (!httpsx_header_pair_ok(extra, index)) return false;
    }
    return true;
}

void httpsx_headers_write(core_buf_t *out, const httpsx_extra_t *extra)
{
    if (extra == NULL) {
        return;
    }
    for (uint8_t index = 0; index < extra->count && index < HTTPSX_HEADERS; index++) {
        core_buf_put_str(out, extra->headers[index].name);
        core_buf_put_char(out, ':');
        core_buf_put_char(out, ' ');
        core_buf_put_str(out, extra->headers[index].value);
        core_buf_put_char(out, '\r');
        core_buf_put_char(out, '\n');
    }
}
