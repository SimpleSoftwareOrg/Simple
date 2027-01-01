#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/webhead/src/webhead_parts.h"
#include "lib/drv/webhead/webhead.h"

enum { WEBHEAD_DECIMAL_BASE = 10 };

static const char WEBHEAD_POST[] = "POST";
static const char WEBHEAD_JSON[] = "application/json";

static bool may_repeat(uint32_t index) {
    return index == WEBHEAD_FIELD_RANGE || index == WEBHEAD_FIELD_IF_RANGE || index == WEBHEAD_FIELD_HOST ||
           index == WEBHEAD_FIELD_COOKIE || index == WEBHEAD_FIELD_FELT || index == WEBHEAD_FIELD_FELT_LINKS;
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

static uint16_t webhead_write_head_ok(const webhead_fields *fields, core_str_t origin) {
    uint16_t status = webhead_single_check(fields, false);
    const webhead_field *type;
    if (status != 0) return status;
    if (!webhead_writing_passes(fields, origin)) return WEBHEAD_FORBIDDEN;
    if (!webhead_equal(fields->method, core_str_from_cstr(WEBHEAD_POST))) return WEBHEAD_METHOD;
    type = &fields->field[WEBHEAD_FIELD_TYPE];
    if (type->count != 1 || !webhead_equal_folded(type->value, core_str_from_cstr(WEBHEAD_JSON))) return WEBHEAD_MEDIA_TYPE;
    return 0;
}

uint16_t webhead_write_check(const webhead_fields *fields, core_str_t origin, size_t length_max, size_t *length) {
    uint16_t status;
    if (length == NULL) return WEBHEAD_BAD_REQUEST;
    *length = 0;
    if (fields == NULL || origin.ptr == NULL || origin.len == 0 || length_max == 0) return WEBHEAD_BAD_REQUEST;
    status = webhead_write_head_ok(fields, origin);
    if (status != 0) return status;
    return webhead_length_check(fields, length_max, false, length);
}
