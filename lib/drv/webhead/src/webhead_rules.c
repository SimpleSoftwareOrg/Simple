#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/webhead/webhead.h"

enum { WEBHEAD_DECIMAL_BASE = 10 };

static bool may_repeat(uint32_t index) {
    return index == WEBHEAD_FIELD_RANGE || index == WEBHEAD_FIELD_IF_RANGE || index == WEBHEAD_FIELD_HOST ||
           index == WEBHEAD_FIELD_COOKIE;
}

uint16_t webhead_single_check(const webhead_fields *fields, bool reading) {
    if (fields->field[WEBHEAD_FIELD_TRANSFER].count != 0 || fields->field[WEBHEAD_FIELD_EXPECT].count != 0) return WEBHEAD_BAD_REQUEST;
    for (uint32_t index = 0; index < WEBHEAD_FIELD_COUNT; index++) {
        if (reading && index == WEBHEAD_FIELD_FETCH_SITE) continue;
        if (may_repeat(index)) continue;
        if (fields->field[index].count > 1) return WEBHEAD_BAD_REQUEST;
    }
    return 0;
}

static bool appended(size_t *total, size_t digit, size_t total_max) {
    size_t shifted;
    if (*total > total_max / WEBHEAD_DECIMAL_BASE) return false;
    shifted = *total * WEBHEAD_DECIMAL_BASE;
    if (digit > total_max - shifted) return false;
    *total = shifted + digit;
    return true;
}

static uint16_t counted(webhead_bytes value, size_t length_max, size_t *length) {
    size_t total = 0;
    bool fits = true;
    if (value.len == 0 || value.bytes[0] == '0') return WEBHEAD_BAD_REQUEST;
    for (size_t index = 0; index < value.len; index++) {
        size_t code = value.bytes[index];
        if (code < '0' || code > '9') return WEBHEAD_BAD_REQUEST;
        if (fits) fits = appended(&total, code - '0', length_max);
    }
    if (!fits) return WEBHEAD_TOO_LARGE;
    *length = total;
    return 0;
}

uint16_t webhead_length_check(const webhead_fields *fields, size_t length_max, bool empty_allowed, size_t *length) {
    const webhead_field *field = &fields->field[WEBHEAD_FIELD_LENGTH];
    *length = 0;
    if (field->count != 1) return WEBHEAD_BAD_REQUEST;
    if (empty_allowed && webhead_equal(field->value, core_str_from_cstr("0"))) return 0;
    return counted(field->value, length_max, length);
}
