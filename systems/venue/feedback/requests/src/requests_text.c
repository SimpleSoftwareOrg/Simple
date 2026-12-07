#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/venue/feedback/requests/src/requests_glue.h"

enum { CONTROL_LAST = 0x1F, DELETE_BYTE = 0x7F, TAB_BYTE = 0x09, LINE_FEED_BYTE = 0x0A, ASCII_END = 0x80 };

enum {
    UTF8_THREE_BYTE_SECOND_FIRST = 0xA0,
    UTF8_BEFORE_SURROGATES_SECOND_LAST = 0x9F,
    UTF8_FOUR_BYTE_SECOND_FIRST = 0x90,
    UTF8_UNICODE_END_SECOND_LAST = 0x8F,
    UTF8_THIRD_BYTE_AT = 2
};

static size_t requests_lead_length(uint8_t first) {
    if (first >= UTF8_TWO_BYTE_LEAD_FIRST && first <= UTF8_TWO_BYTE_LEAD_LAST) return UTF8_MULTIBYTE_MIN_LENGTH;
    if (first >= UTF8_THREE_BYTE_LEAD && first <= UTF8_THREE_BYTE_LEAD_LAST) return UTF8_BMP_MAX_LENGTH;
    if (first >= UTF8_FOUR_BYTE_LEAD && first <= UTF8_FOUR_BYTE_LEAD_LAST) return UTF8_MAX_LENGTH;
    return 0;
}

static uint8_t requests_lead_low(uint8_t first) {
    if (first == UTF8_THREE_BYTE_LEAD) return UTF8_THREE_BYTE_SECOND_FIRST;
    return first == UTF8_FOUR_BYTE_LEAD ? UTF8_FOUR_BYTE_SECOND_FIRST : UTF8_CONTINUATION;
}

static uint8_t requests_lead_high(uint8_t first) {
    if (first == UTF8_SURROGATE_LEAD) return UTF8_BEFORE_SURROGATES_SECOND_LAST;
    return first == UTF8_FOUR_BYTE_LEAD_LAST ? UTF8_UNICODE_END_SECOND_LAST : UTF8_CONTINUATION_LAST;
}

static size_t requests_utf8_length(const uint8_t *bytes, size_t available) {
    size_t length;
    if (bytes[0] < ASCII_END) return 1;
    length = requests_lead_length(bytes[0]);
    if (length == 0 || length > available) return 0;
    if (bytes[1] < requests_lead_low(bytes[0]) || bytes[1] > requests_lead_high(bytes[0])) return 0;
    for (size_t place = UTF8_THIRD_BYTE_AT; place < length; place++) {
        if (bytes[place] < UTF8_CONTINUATION || bytes[place] > UTF8_CONTINUATION_LAST) return 0;
    }
    return length;
}

static bool requests_is_forbidden(uint8_t letter, bool breaks_allowed) {
    if (breaks_allowed && (letter == TAB_BYTE || letter == LINE_FEED_BYTE)) return false;
    return letter <= CONTROL_LAST || letter == DELETE_BYTE;
}

bool requests_text_ok(core_str_t text, bool breaks_allowed) {
    const uint8_t *bytes = (const uint8_t *)text.ptr;
    size_t place = 0;
    while (place < text.len) {
        size_t length;
        if (requests_is_forbidden(bytes[place], breaks_allowed)) return false;
        length = requests_utf8_length(bytes + place, text.len - place);
        if (length == 0) return false;
        place += length;
    }
    return true;
}

requests_problem requests_text_problem(core_str_t text, uint8_t field) {
    bool breaks_allowed = field == FEEDBACK_FIELD_BODY || field == FEEDBACK_FIELD_COMMENT;
    if (requests_text_ok(text, breaks_allowed)) return requests_problem_of(REQUESTS_NO_PROBLEM, 0);
    return requests_problem_of(FEEDBACK_REJECT_BAD_TEXT, field);
}
