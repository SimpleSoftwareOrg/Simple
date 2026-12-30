#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/worktime/worktime.h"

enum {
    NIGHT_STARTS_S = 79200,
    NIGHT_ENDS_S = 21600,
    NIGHT_CONVERT_MINUTES = 240,
    NIGHT_DIVISOR = 7,
    MINUTE_S = 60,
    HOUR_S = 3600,
    HOUR_MINUTES = 60
};

static int64_t overlap_seconds(int64_t start_utc, int64_t end_utc, int64_t from_utc, int64_t to_utc) {
    int64_t low = start_utc > from_utc ? start_utc : from_utc;
    int64_t high = end_utc < to_utc ? end_utc : to_utc;
    return high > low ? high - low : 0;
}

static int64_t night_seconds(int64_t start_utc, int64_t end_utc) {
    int32_t first = eutime_local_day(start_utc, WORKTIME_UTC_OFFSET_S) - 1;
    int32_t last = eutime_local_day(end_utc, WORKTIME_UTC_OFFSET_S);
    int64_t total = 0;
    for (int32_t day = first; day <= last; day++) {
        int64_t from_utc = eutime_local_to_utc(day, NIGHT_STARTS_S, WORKTIME_UTC_OFFSET_S);
        int64_t to_utc = eutime_local_to_utc(day + 1, NIGHT_ENDS_S, WORKTIME_UTC_OFFSET_S);
        total += overlap_seconds(start_utc, end_utc, from_utc, to_utc);
    }
    return total;
}

static bool length_ok(int64_t start_utc, int64_t end_utc) {
    if (end_utc <= start_utc || start_utc < 0) return false;
    return end_utc - start_utc <= (int64_t)WORKTIME_SHIFT_MAX_MINUTES * MINUTE_S;
}

static int32_t whole_minutes(int64_t seconds) {
    int32_t minutes = 0;
    for (; seconds >= HOUR_S; seconds -= HOUR_S) minutes += HOUR_MINUTES;
    for (; seconds >= MINUTE_S; seconds -= MINUTE_S) minutes++;
    return minutes;
}

static const int32_t worktime_round_half = 2;

bool worktime_shift_minutes(int64_t start_utc, int64_t end_utc, uint8_t break_minutes, worktime_minutes *result) {
    int32_t length;
    if (result == NULL) return false;
    memset(result, 0, sizeof *result);
    if (!length_ok(start_utc, end_utc) || break_minutes > STAFF_BREAK_MAX) return false;
    length = whole_minutes(end_utc - start_utc);
    result->worked = length > WORKTIME_BREAK_AFTER_MINUTES ? length - break_minutes : length;
    result->night = whole_minutes(night_seconds(start_utc, end_utc));
    if (result->night > result->worked) result->night = result->worked;
    result->converted = result->worked;
    if (result->night >= NIGHT_CONVERT_MINUTES) {
        result->converted += (result->night + NIGHT_DIVISOR / worktime_round_half) / NIGHT_DIVISOR;
    }
    return true;
}
