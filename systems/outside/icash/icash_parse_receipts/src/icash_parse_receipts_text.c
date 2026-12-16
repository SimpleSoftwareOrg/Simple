#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/icash/icash_parse_receipts/src/icash_parse_receipts_part.h"

enum {
    LOCAL_TEXT_BYTES = 19,
    DATE_BYTES = 10,
    HOURS_PER_DAY = 24,
    MINUTES_PER_HOUR = 60,
    SECONDS_PER_MINUTE = 60,
    SECONDS_PER_HOUR = 3600
};

static bool is_digit(char byte) {
    return byte >= '0' && byte <= '9';
}

int32_t icash_parse_receipts_clamp(int64_t value) {
    if (value > INT32_MAX) return INT32_MAX;
    if (value < INT32_MIN) return INT32_MIN;
    return (int32_t)value;
}

static bool two_digits(const char *text, int32_t most, int32_t *value) {
    if (!is_digit(text[0]) || !is_digit(text[1])) return false;
    *value = (text[0] - '0') * 10 + (text[1] - '0');
    return *value <= most;
}

static bool clock_text(const char *text, int32_t *second) {
    int32_t hour, minute, seconds;
    if (text[2] != ':' || text[5] != ':') return false;
    if (!two_digits(text, HOURS_PER_DAY - 1, &hour) || !two_digits(text + 3, MINUTES_PER_HOUR - 1, &minute)) {
        return false;
    }
    if (!two_digits(text + 6, SECONDS_PER_MINUTE - 1, &seconds)) return false;
    *second = hour * SECONDS_PER_HOUR + minute * SECONDS_PER_MINUTE + seconds;
    return true;
}

bool icash_parse_receipts_local_utc(core_str_t text, int64_t *utc) {
    core_str_t day_text;
    int32_t day, second;
    if (text.ptr == NULL || text.len != LOCAL_TEXT_BYTES || text.ptr[DATE_BYTES] != ' ') return false;
    day_text.ptr = text.ptr;
    day_text.len = DATE_BYTES;
    if (!eutime_day_from_text(day_text, &day) || !clock_text(text.ptr + DATE_BYTES + 1, &second)) return false;
    *utc = eutime_local_to_utc(day, second, ICASH_PARSE_RECEIPTS_UTC_OFFSET_S);
    return true;
}

int32_t icash_parse_receipts_night(int64_t utc) {
    return eutime_night(utc, ICASH_PARSE_RECEIPTS_UTC_OFFSET_S);
}
