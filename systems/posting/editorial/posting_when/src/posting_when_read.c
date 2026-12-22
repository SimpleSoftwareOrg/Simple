#include <string.h>

#include "systems/posting/editorial/posting_when/posting_when.h"

enum { LOCAL_TEXT_BYTES = 16 };

static bool digit_value(char letter, uint32_t *out) {
    static const char DIGITS[] = "0123456789";
    for (uint32_t value = 0; value < 10u; value++) {
        if (DIGITS[value] == letter) {
            *out = value;
            return true;
        }
    }
    return false;
}

static bool read_number(core_str_t text, size_t from, size_t digits, uint16_t *out) {
    uint32_t value = 0;
    for (size_t index = from; index < from + digits; index++) {
        uint32_t digit = 0;
        if (!digit_value(text.ptr[index], &digit)) {
            return false;
        }
        value = value * 10u + digit;
    }
    memcpy(out, &value, sizeof *out);
    return true;
}

static bool read_small(core_str_t text, size_t from, uint8_t *out) {
    uint16_t value = 0;
    if (!read_number(text, from, 2u, &value)) {
        return false;
    }
    memcpy(out, &value, sizeof *out);
    return true;
}

static bool marks_in_place(core_str_t text) {
    return text.ptr[4] == '-' && text.ptr[7] == '-' && text.ptr[10] == ' ' && text.ptr[13] == ':';
}

static bool read_day(core_str_t text, posting_when_moment *moment) {
    return read_number(text, 0u, 4u, &moment->year) && read_small(text, 5u, &moment->month) &&
           read_small(text, 8u, &moment->day);
}

static bool read_clock(core_str_t text, posting_when_moment *moment) {
    return read_small(text, 11u, &moment->hour) && read_small(text, 14u, &moment->minute) && moment->hour < 24u &&
           moment->minute < 60u;
}

bool posting_when_read(core_str_t text, posting_when_moment *out) {
    posting_when_moment moment = {0};
    if (out == NULL || text.ptr == NULL || text.len != LOCAL_TEXT_BYTES || !marks_in_place(text)) {
        return false;
    }
    if (!read_day(text, &moment) || !read_clock(text, &moment)) {
        return false;
    }
    *out = moment;
    return true;
}
