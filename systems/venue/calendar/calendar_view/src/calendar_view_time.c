#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/units.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/calendar/calendar_view/src/calendar_view_glue.h"

enum {
    CLOCK_DIGITS = 2,
    MINUTE_COLON_AT = CLOCK_DIGITS,
    MINUTE_AT = MINUTE_COLON_AT + 1,
    CLOCK_BYTES = MINUTE_AT + CLOCK_DIGITS,
    LAST_DAY = CALENDAR_NIGHT_MAX
};

enum {
    YEAR_DIGITS = 4,
    MONTH_DIGITS = 2,
    DAY_DIGITS = 2,
    MONTH_DASH_AT = YEAR_DIGITS,
    MONTH_AT = MONTH_DASH_AT + 1,
    DAY_DASH_AT = MONTH_AT + MONTH_DIGITS,
    DAY_AT = DAY_DASH_AT + 1,
    DATE_END_AT = DAY_AT + DAY_DIGITS,
    CLOCK_AT = DATE_END_AT + 1,
    SECOND_COLON_AT = CLOCK_AT + CLOCK_BYTES,
    SECOND_AT = SECOND_COLON_AT + 1,
    ZONE_AT = SECOND_AT + CLOCK_DIGITS
};

_Static_assert(ZONE_AT + 1 == CALENDAR_VIEW_ISO_BYTES, "the zone is the last sign");

static const int64_t last_second_of_9999 = 253402300799;
static const int64_t last_local_second = (int64_t)(LAST_DAY + 1) * CORE_SECONDS_PER_DAY - 1;

typedef struct calendar_view_clock {
    int32_t day;
    int32_t minute;
} calendar_view_clock;

int64_t calendar_view_seconds_of(int64_t time_us) {
    if (time_us == INT64_MIN) return 0;
    return time_us / CORE_MICROS_PER_SECOND;
}

static int64_t calendar_view_clamped(int64_t seconds, int64_t last) {
    if (seconds < 0) return 0;
    return seconds > last ? last : seconds;
}

static void calendar_view_digits(char *out, int64_t value, int width) {
    for (int index = width - 1; index >= 0; index--) {
        out[index] = '0' + value % CORE_DECIMAL_BASE;
        value /= CORE_DECIMAL_BASE;
    }
}

static void calendar_view_hours_minutes(char out[CLOCK_BYTES], int64_t minute) {
    calendar_view_digits(out, minute / CORE_MINUTES_PER_HOUR, CLOCK_DIGITS);
    out[MINUTE_COLON_AT] = ':';
    calendar_view_digits(out + MINUTE_AT, minute % CORE_MINUTES_PER_HOUR, CLOCK_DIGITS);
}

void calendar_view_iso(char out[CALENDAR_VIEW_ISO_BYTES], int64_t seconds) {
    int64_t clamped = calendar_view_clamped(seconds, last_second_of_9999);
    int64_t second_of_day = clamped % CORE_SECONDS_PER_DAY;
    eutime_date date = eutime_date_of_day(core_clamp_i32(clamped / CORE_SECONDS_PER_DAY));
    calendar_view_digits(out, date.year, YEAR_DIGITS);
    out[MONTH_DASH_AT] = '-';
    calendar_view_digits(out + MONTH_AT, date.month, MONTH_DIGITS);
    out[DAY_DASH_AT] = '-';
    calendar_view_digits(out + DAY_AT, date.day, DAY_DIGITS);
    out[DATE_END_AT] = 'T';
    calendar_view_hours_minutes(out + CLOCK_AT, second_of_day / CORE_SECONDS_PER_MINUTE);
    out[SECOND_COLON_AT] = ':';
    calendar_view_digits(out + SECOND_AT, second_of_day % CORE_SECONDS_PER_MINUTE, CLOCK_DIGITS);
    out[ZONE_AT] = 'Z';
}

static calendar_view_clock calendar_view_clock_of(int64_t utc) {
    int64_t seconds = calendar_view_clamped(utc, last_local_second);
    int64_t local = seconds + eutime_offset_s(seconds, VENUE_CALENDAR_UTC_OFFSET_S);
    calendar_view_clock clock;
    if (local > last_local_second) local = last_local_second;
    clock.day = core_clamp_i32(local / CORE_SECONDS_PER_DAY);
    clock.minute = core_clamp_i32(local % CORE_SECONDS_PER_DAY / CORE_SECONDS_PER_MINUTE);
    return clock;
}

static void calendar_view_put_clock(rows *builder, int32_t minute) {
    char shown[CLOCK_BYTES];
    calendar_view_hours_minutes(shown, minute);
    rows_text(builder, CALENDAR_VIEW_KEY_SPAN, (core_str_t){shown, sizeof shown});
}

void calendar_view_put_span(rows *builder, int64_t start_utc, int64_t end_utc) {
    calendar_view_clock start = calendar_view_clock_of(start_utc);
    calendar_view_clock end = calendar_view_clock_of(end_utc);
    calendar_view_put_clock(builder, start.minute);
    rows_literal(builder, "-");
    if (end.day != start.day && end.day != start.day + 1) {
        words_put_date(builder, CALENDAR_VIEW_KEY_SPAN, end.day);
        rows_literal(builder, " ");
    }
    calendar_view_put_clock(builder, end.minute);
}
