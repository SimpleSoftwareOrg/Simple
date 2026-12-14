#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/icash/icash_lines/src/icash_lines_part.h"

enum {
    LOCAL_TEXT_BYTES = 19,
    DATE_BYTES = 10,
    HOURS_PER_DAY = 24,
    MINUTES_PER_HOUR = 60,
    SECONDS_PER_MINUTE = 60,
    SECONDS_PER_HOUR = 3600,
    DECIMAL_BASE = 10
};

static const char unset_time[] = "0000-00-00 00:00:00";

static bool two_digits(const char *text, int32_t most, int32_t *value) {
    uint8_t tens = icash_lines_digit(text[0]), ones = icash_lines_digit(text[1]);
    if (tens >= DECIMAL_BASE || ones >= DECIMAL_BASE) return false;
    *value = tens * DECIMAL_BASE + ones;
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

bool icash_lines_local_utc(core_str_t text, int64_t *utc) {
    core_str_t day_text;
    int32_t day, second;
    if (text.ptr == NULL || text.len != LOCAL_TEXT_BYTES || text.ptr[DATE_BYTES] != ' ') return false;
    if (icash_lines_text_is(text, unset_time)) {
        *utc = 0;
        return true;
    }
    day_text.ptr = text.ptr;
    day_text.len = DATE_BYTES;
    if (!eutime_day_from_text(day_text, &day) || !clock_text(text.ptr + DATE_BYTES + 1, &second)) return false;
    *utc = eutime_local_to_utc(day, second, ICASH_LINES_UTC_OFFSET_S);
    return true;
}
