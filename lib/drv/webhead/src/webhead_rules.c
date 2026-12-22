#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/webhead/webhead.h"

enum { WEBHEAD_DECIMAL_BASE = 10 };

static const char SAME_ORIGIN[] = "same-origin";
static const char TYPED_ADDRESS[] = "none";
static const char SAME_SITE[] = "same-site";
static const char OTHER_SITE[] = "cross-site";

bool webhead_fields_single(const webhead_fields *fields, bool reading) {
    if (fields->field[WEBHEAD_FIELD_TRANSFER].count != 0 || fields->field[WEBHEAD_FIELD_EXPECT].count != 0) return false;
    for (uint32_t index = 0; index < WEBHEAD_FIELD_COUNT; index++) {
        if (reading && index == WEBHEAD_FIELD_FETCH_SITE) continue;
        if (index == WEBHEAD_FIELD_RANGE || index == WEBHEAD_FIELD_IF_RANGE) continue;
        if (fields->field[index].count > 1) return false;
    }
    return true;
}

static bool from_elsewhere(webhead_bytes fetch_site) {
    return webhead_equal(fetch_site, core_str_from_cstr(SAME_SITE)) || webhead_equal(fetch_site, core_str_from_cstr(OTHER_SITE));
}

bool webhead_reading_ok(const webhead_fields *fields, core_str_t origin, const webhead_reading *asked) {
    const webhead_field *sent = &fields->field[WEBHEAD_FIELD_ORIGIN];
    const webhead_field *fetch_site = &fields->field[WEBHEAD_FIELD_FETCH_SITE];
    if (fetch_site->count > 1) return false;
    if (sent->count != 0 && !webhead_equal(sent->value, origin)) return false;
    if (fetch_site->count == 0) return asked->site_optional;
    if (webhead_equal(fetch_site->value, core_str_from_cstr(SAME_ORIGIN))) return true;
    if (webhead_equal(fetch_site->value, core_str_from_cstr(TYPED_ADDRESS))) return true;
    return from_elsewhere(fetch_site->value) && asked->page_itself;
}

bool webhead_writing_ok(const webhead_fields *fields, core_str_t origin) {
    const webhead_field *sent = &fields->field[WEBHEAD_FIELD_ORIGIN];
    const webhead_field *fetch_site = &fields->field[WEBHEAD_FIELD_FETCH_SITE];
    if (sent->count == 0 || fetch_site->count == 0) return false;
    if (!webhead_equal(sent->value, origin)) return false;
    return webhead_equal(fetch_site->value, core_str_from_cstr(SAME_ORIGIN));
}

static bool appended(size_t *total, size_t digit, size_t total_max) {
    size_t shifted;
    if (*total > total_max / WEBHEAD_DECIMAL_BASE) return false;
    shifted = *total * WEBHEAD_DECIMAL_BASE;
    if (digit > total_max - shifted) return false;
    *total = shifted + digit;
    return true;
}

uint16_t webhead_length(webhead_bytes value, size_t length_max, size_t *length) {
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
