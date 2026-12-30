#include <string.h>

#include "lib/base/core/units.h"
#include "systems/posting/editorial/posting_when/posting_when.h"

enum {
    LOCAL_YEAR_DIGITS = 4,
    LOCAL_SMALL_DIGITS = 2,
    LOCAL_MONTH_MARK_AT = LOCAL_YEAR_DIGITS,
    LOCAL_MONTH_AT,
    LOCAL_DAY_MARK_AT = LOCAL_MONTH_AT + LOCAL_SMALL_DIGITS,
    LOCAL_DAY_AT,
    LOCAL_HOUR_MARK_AT = LOCAL_DAY_AT + LOCAL_SMALL_DIGITS,
    LOCAL_HOUR_AT,
    LOCAL_MINUTE_MARK_AT = LOCAL_HOUR_AT + LOCAL_SMALL_DIGITS,
    LOCAL_MINUTE_AT,
    LOCAL_TEXT_BYTES = LOCAL_MINUTE_AT + LOCAL_SMALL_DIGITS
};

static bool digit_value(char letter, uint32_t *out) {
    static const char DIGITS[] = "0123456789";
    for (uint32_t value = 0; value < CORE_DECIMAL_BASE; value++) {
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
        value = value * CORE_DECIMAL_BASE + digit;
    }
    memcpy(out, &value, sizeof *out);
    return true;
}

static bool read_small(core_str_t text, size_t from, uint8_t *out) {
    uint16_t value = 0;
    if (!read_number(text, from, LOCAL_SMALL_DIGITS, &value)) {
        return false;
    }
    memcpy(out, &value, sizeof *out);
    return true;
}

static bool marks_in_place(core_str_t text) {
    return text.ptr[LOCAL_MONTH_MARK_AT] == '-' && text.ptr[LOCAL_DAY_MARK_AT] == '-' && text.ptr[LOCAL_HOUR_MARK_AT] == ' ' &&
           text.ptr[LOCAL_MINUTE_MARK_AT] == ':';
}

static bool read_day(core_str_t text, posting_when_moment *moment) {
    return read_number(text, 0u, LOCAL_YEAR_DIGITS, &moment->year) && read_small(text, LOCAL_MONTH_AT, &moment->month) &&
           read_small(text, LOCAL_DAY_AT, &moment->day);
}

static bool read_clock(core_str_t text, posting_when_moment *moment) {
    return read_small(text, LOCAL_HOUR_AT, &moment->hour) && read_small(text, LOCAL_MINUTE_AT, &moment->minute) && moment->hour < CORE_HOURS_PER_DAY &&
           moment->minute < CORE_MINUTES_PER_HOUR;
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
