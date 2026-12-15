#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/media/src/media_internal.h"

enum { FOLD_OFFSET = 32, HTAB = 9, SPACE = 32, TILDE = 126, DELETE = 127, VERSION_BYTES = 8 };

static const unsigned char TOKEN_SIGNS[] = "!#$%&'*+-.^_`|~";
static const char VERSION[] = "HTTP/1.1";
static const char *const FIELD_NAMES[MEDIA_FIELD_COUNT] = {
    "content-length", "content-type", "origin", "sec-fetch-site", "cf-access-jwt-assertion", "transfer-encoding", "expect",
    "range", "if-range"};

static uint32_t folded(uint32_t code) {
    if (code >= 'A' && code <= 'Z') return code + FOLD_OFFSET;
    return code;
}

static bool is_token_byte(uint32_t code) {
    if ((code >= '0' && code <= '9') || (folded(code) >= 'a' && folded(code) <= 'z')) return true;
    for (size_t index = 0; index + 1u < sizeof TOKEN_SIGNS; index++) {
        if (TOKEN_SIGNS[index] == code) return true;
    }
    return false;
}

static bool is_value_byte(uint32_t code) {
    return code == HTAB || (code >= SPACE && code <= TILDE) || code > DELETE;
}

static bool is_blank(uint32_t code) {
    return code == HTAB || code == SPACE;
}

static size_t token_run(media_bytes line, size_t from) {
    size_t index = from;
    while (index < line.len && is_token_byte(line.bytes[index])) index++;
    return index;
}

bool media_bytes_equal(media_bytes bytes, core_str_t text) {
    return bytes.len == text.len && (text.len == 0 || memcmp(bytes.bytes, text.ptr, text.len) == 0);
}

bool media_bytes_equal_folded(media_bytes bytes, core_str_t text) {
    if (bytes.len != text.len) return false;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char wanted = 0;
        memcpy(&wanted, text.ptr + index, 1u);
        if (folded(bytes.bytes[index]) != folded(wanted)) return false;
    }
    return true;
}

static bool next_line(const unsigned char *bytes, size_t end, size_t *position, media_bytes *line) {
    size_t start = *position;
    size_t index = start;
    while (index + 1u < end && bytes[index] != '\r') index++;
    if (index + 1u >= end || bytes[index + 1u] != '\n') return false;
    *line = (media_bytes){.bytes = bytes + start, .len = index - start};
    *position = index + 2u;
    return true;
}

static size_t target_run(media_bytes line, size_t from) {
    size_t index = from;
    while (index < line.len && line.bytes[index] > SPACE && line.bytes[index] < DELETE) index++;
    return index;
}

static bool request_line(media_bytes line, media_fields *fields) {
    size_t method_end = token_run(line, 0);
    size_t target_end;
    if (method_end == 0 || method_end >= line.len || line.bytes[method_end] != ' ') return false;
    target_end = target_run(line, method_end + 1u);
    if (target_end == method_end + 1u || line.len - target_end != VERSION_BYTES + 1u) return false;
    if (line.bytes[target_end] != ' ' || memcmp(line.bytes + target_end + 1u, VERSION, VERSION_BYTES) != 0) return false;
    fields->method = (media_bytes){.bytes = line.bytes, .len = method_end};
    fields->target = (media_bytes){.bytes = line.bytes + method_end + 1u, .len = target_end - method_end - 1u};
    return true;
}

static void record(media_bytes name, media_bytes value, media_fields *fields) {
    for (uint32_t index = 0; index < MEDIA_FIELD_COUNT; index++) {
        if (!media_bytes_equal_folded(name, core_str_from_cstr(FIELD_NAMES[index]))) continue;
        if (fields->field[index].count == 0) fields->field[index].value = value;
        fields->field[index].count++;
        return;
    }
}

static bool header_line(media_bytes line, media_fields *fields) {
    size_t name_end = token_run(line, 0);
    size_t start;
    size_t stop = line.len;
    if (name_end == 0 || name_end >= line.len || line.bytes[name_end] != ':') return false;
    start = name_end + 1u;
    while (start < line.len && is_blank(line.bytes[start])) start++;
    for (size_t index = start; index < line.len; index++) {
        if (!is_value_byte(line.bytes[index])) return false;
    }
    while (stop > start && is_blank(line.bytes[stop - 1u])) stop--;
    record((media_bytes){.bytes = line.bytes, .len = name_end}, (media_bytes){.bytes = line.bytes + start, .len = stop - start},
           fields);
    return true;
}

uint16_t media_head_scan(const unsigned char *bytes, size_t end, media_fields *fields) {
    size_t position = 0;
    media_bytes line;
    memset(fields, 0, sizeof *fields);
    if (!next_line(bytes, end, &position, &line) || !request_line(line, fields)) return MEDIA_STATUS_BAD_REQUEST;
    while (position < end) {
        if (!next_line(bytes, end, &position, &line)) return MEDIA_STATUS_BAD_REQUEST;
        if (line.len == 0) return 0;
        if (!header_line(line, fields)) return MEDIA_STATUS_BAD_REQUEST;
    }
    return MEDIA_STATUS_BAD_REQUEST;
}
