#include <string.h>

#include "lib/base/core/units.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/d1/d1_text/d1_text.h"

enum {
    KEY_BYTES = 23, FRACTION_MAX = 6, MS_DIGITS = 3, ARRIVAL_COLON_AT = 2, ARRIVAL_MINUTE_AT = ARRIVAL_COLON_AT + 1,
    ARRIVAL_BYTES = 5, HUNDRED = 100, NOT_DIGIT = 10, ARRIVAL_HOUR_TENS_MAX = 2, ARRIVAL_MINUTE_TENS_MAX = 5
};

static const int64_t ms_per_day = 86400000;
static const char utc_zone[] = "+00:00";
static const char decimal_digits[CORE_DECIMAL_BASE + 1] = "0123456789";

static uint8_t digit_value(char byte) {
    for (uint8_t place = 0; place < CORE_DECIMAL_BASE; place++) {
        if (decimal_digits[place] == byte) return place;
    }
    return NOT_DIGIT;
}

static bool is_digit(char byte) { return digit_value(byte) != NOT_DIGIT; }

static bool day_clock_ms(core_str_t text, int64_t *millis) {
    int32_t day, second;
    if (!eutime_day_second_read(text, &day, &second) || text.ptr[EUTIME_DAY_TEXT_BYTES] != 'T') return false;
    *millis = (int64_t)day * ms_per_day + (int64_t)second * CORE_MILLIS_PER_SECOND;
    return true;
}

static bool fraction_ms(core_str_t rest, size_t *used, int64_t *millis) {
    size_t digits = 0;
    int64_t value = 0, scale = HUNDRED;
    *used = 0;
    *millis = 0;
    if (rest.len == 0 || rest.ptr[0] != '.') return true;
    while (1 + digits < rest.len && is_digit(rest.ptr[1 + digits])) {
        if (digits < MS_DIGITS) value += digit_value(rest.ptr[1 + digits]) * scale;
        scale /= CORE_DECIMAL_BASE;
        digits++;
    }
    if (digits == 0 || digits > FRACTION_MAX) return false;
    *used = 1 + digits;
    *millis = value;
    return true;
}

static bool zone_is_utc(core_str_t zone) {
    if (zone.len == 1) return zone.ptr[0] == 'Z';
    return zone.len == sizeof utc_zone - 1 && memcmp(zone.ptr, utc_zone, zone.len) == 0;
}

bool d1_text_time_ms(core_str_t text, int64_t *millis) {
    int64_t whole, part;
    size_t used;
    core_str_t rest;
    if (!day_clock_ms(text, &whole)) return false;
    rest = (core_str_t){text.ptr + EUTIME_STAMP_TEXT_BYTES, text.len - EUTIME_STAMP_TEXT_BYTES};
    if (!fraction_ms(rest, &used, &part)) return false;
    if (!zone_is_utc((core_str_t){rest.ptr + used, rest.len - used})) return false;
    *millis = whole + part;
    return true;
}

bool d1_text_key_ms(core_str_t text, int64_t *millis) {
    int64_t whole, part;
    size_t used;
    if (text.len != KEY_BYTES || !day_clock_ms(text, &whole)) return false;
    if (!fraction_ms((core_str_t){text.ptr + EUTIME_STAMP_TEXT_BYTES, KEY_BYTES - EUTIME_STAMP_TEXT_BYTES}, &used, &part)) return false;
    if (used != KEY_BYTES - EUTIME_STAMP_TEXT_BYTES) return false;
    *millis = whole + part;
    return true;
}

static bool arrival_pair(const char *text, uint8_t tens_max, uint16_t *value) {
    if (digit_value(text[0]) > tens_max || !is_digit(text[1])) return false;
    *value = digit_value(text[0]) * CORE_DECIMAL_BASE + digit_value(text[1]);
    return true;
}

bool d1_text_arrival(core_str_t text, uint16_t *minutes) {
    uint16_t hours, rest;
    if (text.ptr == NULL || text.len != ARRIVAL_BYTES || text.ptr[ARRIVAL_COLON_AT] != ':') return false;
    if (!arrival_pair(text.ptr, ARRIVAL_HOUR_TENS_MAX, &hours)) return false;
    if (!arrival_pair(text.ptr + ARRIVAL_MINUTE_AT, ARRIVAL_MINUTE_TENS_MAX, &rest)) return false;
    *minutes = hours * CORE_MINUTES_PER_HOUR + rest;
    return true;
}
