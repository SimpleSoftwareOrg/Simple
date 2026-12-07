#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/venue/people/people/src/people_glue.h"

enum { EMAIL_MIN_BYTES = 3, ASCII_SPACE = 0x20, ASCII_LAST_PRINTABLE = 0x7E, ASCII_DELETE = 0x7F };

enum {
    UTF8_THREE_BYTE_SECOND_FIRST = 0xA0,
    UTF8_BEFORE_SURROGATES_SECOND_LAST = 0x9F,
    UTF8_FOUR_BYTE_SECOND_FIRST = 0x90,
    UTF8_UNICODE_END_SECOND_LAST = 0x8F,
    UTF8_THIRD_BYTE_AT = 2
};

static size_t people_lead_length(uint8_t first) {
    if (first >= UTF8_TWO_BYTE_LEAD_FIRST && first <= UTF8_TWO_BYTE_LEAD_LAST) return UTF8_MULTIBYTE_MIN_LENGTH;
    if (first >= UTF8_THREE_BYTE_LEAD && first <= UTF8_THREE_BYTE_LEAD_LAST) return UTF8_BMP_MAX_LENGTH;
    if (first >= UTF8_FOUR_BYTE_LEAD && first <= UTF8_FOUR_BYTE_LEAD_LAST) return UTF8_MAX_LENGTH;
    return 0;
}

static uint8_t people_lead_low(uint8_t first) {
    if (first == UTF8_THREE_BYTE_LEAD) return UTF8_THREE_BYTE_SECOND_FIRST;
    return first == UTF8_FOUR_BYTE_LEAD ? UTF8_FOUR_BYTE_SECOND_FIRST : UTF8_CONTINUATION;
}

static uint8_t people_lead_high(uint8_t first) {
    if (first == UTF8_SURROGATE_LEAD) return UTF8_BEFORE_SURROGATES_SECOND_LAST;
    return first == UTF8_FOUR_BYTE_LEAD_LAST ? UTF8_UNICODE_END_SECOND_LAST : UTF8_CONTINUATION_LAST;
}

static size_t people_utf8_length(const uint8_t *bytes, size_t available) {
    size_t length;
    if (bytes[0] < UTF8_ONE_BYTE_LIMIT) return 1;
    length = people_lead_length(bytes[0]);
    if (length == 0 || length > available) return 0;
    if (bytes[1] < people_lead_low(bytes[0]) || bytes[1] > people_lead_high(bytes[0])) return 0;
    for (size_t place = UTF8_THIRD_BYTE_AT; place < length; place++) {
        if (bytes[place] < UTF8_CONTINUATION || bytes[place] > UTF8_CONTINUATION_LAST) return 0;
    }
    return length;
}

static bool people_is_control(uint8_t letter) {
    return letter < ASCII_SPACE || letter == ASCII_DELETE;
}

static bool people_utf8_without_control(const uint8_t *bytes, size_t count) {
    size_t place = 0;
    while (place < count) {
        size_t length;
        if (people_is_control(bytes[place])) return false;
        length = people_utf8_length(bytes + place, count - place);
        if (length == 0) return false;
        place += length;
    }
    return true;
}

bool people_name_ok(core_str_t name) {
    const uint8_t *bytes = (const uint8_t *)name.ptr;
    if (bytes == NULL || name.len == 0 || name.len > PEOPLE_NAME_MAX) return false;
    if (bytes[0] == ASCII_SPACE || bytes[name.len - 1u] == ASCII_SPACE) return false;
    return people_utf8_without_control(bytes, name.len);
}

static bool people_is_email_byte(uint8_t letter) {
    return letter > ASCII_SPACE && letter <= ASCII_LAST_PRINTABLE;
}

bool people_email_ok(core_str_t email) {
    size_t signs = 0;
    if (email.ptr == NULL || email.len < EMAIL_MIN_BYTES || email.len > PEOPLE_EMAIL_MAX) return false;
    for (size_t place = 0; place < email.len; place++) {
        if (!people_is_email_byte((uint8_t)email.ptr[place])) return false;
        if (email.ptr[place] == '@') signs++;
    }
    return signs == 1u && email.ptr[0] != '@' && email.ptr[email.len - 1u] != '@';
}

core_str_t people_local_part(core_str_t email) {
    const char *sign = email.len == 0 ? NULL : memchr(email.ptr, '@', email.len);
    return (core_str_t){email.ptr, sign == NULL ? email.len : (size_t)(sign - email.ptr)};
}

bool people_same_text(core_str_t left, core_str_t right) {
    if (left.len != right.len) return false;
    return left.len == 0 || memcmp(left.ptr, right.ptr, left.len) == 0;
}
