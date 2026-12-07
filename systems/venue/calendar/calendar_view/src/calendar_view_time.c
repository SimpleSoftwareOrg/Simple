#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/calendar/calendar_view/src/calendar_view_glue.h"

enum {
    SECONDS_MINUTE = 60,
    SECONDS_HOUR = 3600,
    SECONDS_DAY = 86400,
    MINUTES_HOUR = 60,
    CLOCK_BYTES = 5,
    LAST_DAY = CALENDAR_NIGHT_MAX
};

enum {
    DAYS_PER_ERA = 146097,
    ERA_LAST_DAY = DAYS_PER_ERA - 1,
    YEARS_PER_ERA = 400,
    DAYS_PER_COMMON_YEAR = 365,
    YEARS_PER_LEAP_CYCLE = 4,
    YEARS_PER_CENTURY = 100,
    DAYS_PER_FOUR_COMMON_YEARS = YEARS_PER_LEAP_CYCLE * DAYS_PER_COMMON_YEAR,
    DAYS_PER_CENTURY = 36524,
    MONTH_CYCLE_DAYS = 153,
    MONTH_CYCLE_MONTHS = 5,
    MONTH_CYCLE_ROUNDING = 2,
    MARCH = 3,
    FEBRUARY = 2,
    JANUARY_FROM_MARCH = 10,
    MONTHS_PER_YEAR = 12,
    MONTHS_BACK_FROM_SHIFTED = MONTHS_PER_YEAR - MARCH
};

enum {
    DECIMAL_BASE = 10,
    YEAR_DIGITS = 4,
    FIELD_DIGITS = 2,
    ISO_MONTH_DASH_AT = YEAR_DIGITS,
    ISO_MONTH_AT = ISO_MONTH_DASH_AT + 1,
    ISO_DAY_DASH_AT = ISO_MONTH_AT + FIELD_DIGITS,
    ISO_DAY_AT = ISO_DAY_DASH_AT + 1,
    ISO_TIME_MARK_AT = ISO_DAY_AT + FIELD_DIGITS,
    ISO_HOUR_AT = ISO_TIME_MARK_AT + 1,
    ISO_MINUTE_COLON_AT = ISO_HOUR_AT + FIELD_DIGITS,
    ISO_MINUTE_AT = ISO_MINUTE_COLON_AT + 1,
    ISO_SECOND_COLON_AT = ISO_MINUTE_AT + FIELD_DIGITS,
    ISO_SECOND_AT = ISO_SECOND_COLON_AT + 1,
    ISO_ZONE_AT = ISO_SECOND_AT + FIELD_DIGITS,
    CLOCK_COLON_AT = FIELD_DIGITS,
    CLOCK_MINUTE_AT = CLOCK_COLON_AT + 1
};

static const int64_t last_second_of_9999 = 253402300799;
static const int64_t last_local_second = (int64_t)(LAST_DAY + 1) * SECONDS_DAY - 1;
static const int64_t days_from_year_0_to_1970 = 719468;

typedef struct calendar_view_civil {
    int64_t year;
    int64_t month;
    int64_t day;
} calendar_view_civil;

typedef struct calendar_view_clock {
    int32_t day;
    int32_t minute;
} calendar_view_clock;

int64_t calendar_view_seconds_of(int64_t time_us) {
    const int64_t microseconds = 1000000;
    if (time_us == INT64_MIN) return 0;
    return time_us / microseconds;
}

static int64_t calendar_view_clamped(int64_t seconds, int64_t last) {
    if (seconds < 0) return 0;
    return seconds > last ? last : seconds;
}

static calendar_view_civil calendar_view_civil_of(int64_t days_since_1970) {
    int64_t shifted = days_since_1970 + days_from_year_0_to_1970;
    int64_t era = shifted / DAYS_PER_ERA;
    int64_t day_of_era = shifted - era * DAYS_PER_ERA;
    int64_t year_of_era = (day_of_era - day_of_era / DAYS_PER_FOUR_COMMON_YEARS + day_of_era / DAYS_PER_CENTURY -
                           day_of_era / ERA_LAST_DAY) /
                          DAYS_PER_COMMON_YEAR;
    int64_t day_of_year = day_of_era - (DAYS_PER_COMMON_YEAR * year_of_era + year_of_era / YEARS_PER_LEAP_CYCLE -
                                        year_of_era / YEARS_PER_CENTURY);
    int64_t month_from_march = (MONTH_CYCLE_MONTHS * day_of_year + MONTH_CYCLE_ROUNDING) / MONTH_CYCLE_DAYS;
    calendar_view_civil civil;
    civil.day = day_of_year - (MONTH_CYCLE_DAYS * month_from_march + MONTH_CYCLE_ROUNDING) / MONTH_CYCLE_MONTHS + 1;
    civil.month = month_from_march < JANUARY_FROM_MARCH ? month_from_march + MARCH
                                                        : month_from_march - MONTHS_BACK_FROM_SHIFTED;
    civil.year = year_of_era + era * YEARS_PER_ERA + (civil.month <= FEBRUARY ? 1 : 0);
    return civil;
}

static void calendar_view_digits(char *out, int64_t value, int width) {
    for (int index = width - 1; index >= 0; index--) {
        out[index] = (char)('0' + value % DECIMAL_BASE);
        value /= DECIMAL_BASE;
    }
}

void calendar_view_iso(char out[CALENDAR_VIEW_ISO_BYTES], int64_t seconds) {
    int64_t clamped = calendar_view_clamped(seconds, last_second_of_9999);
    int64_t second_of_day = clamped % SECONDS_DAY;
    calendar_view_civil civil = calendar_view_civil_of(clamped / SECONDS_DAY);
    calendar_view_digits(out, civil.year, YEAR_DIGITS);
    out[ISO_MONTH_DASH_AT] = '-';
    calendar_view_digits(out + ISO_MONTH_AT, civil.month, FIELD_DIGITS);
    out[ISO_DAY_DASH_AT] = '-';
    calendar_view_digits(out + ISO_DAY_AT, civil.day, FIELD_DIGITS);
    out[ISO_TIME_MARK_AT] = 'T';
    calendar_view_digits(out + ISO_HOUR_AT, second_of_day / SECONDS_HOUR, FIELD_DIGITS);
    out[ISO_MINUTE_COLON_AT] = ':';
    calendar_view_digits(out + ISO_MINUTE_AT, second_of_day % SECONDS_HOUR / SECONDS_MINUTE, FIELD_DIGITS);
    out[ISO_SECOND_COLON_AT] = ':';
    calendar_view_digits(out + ISO_SECOND_AT, second_of_day % SECONDS_MINUTE, FIELD_DIGITS);
    out[ISO_ZONE_AT] = 'Z';
}

static calendar_view_clock calendar_view_clock_of(int64_t utc) {
    int64_t seconds = calendar_view_clamped(utc, last_local_second);
    int64_t local = seconds + eutime_offset_s(seconds, VENUE_CALENDAR_UTC_OFFSET_S);
    calendar_view_clock clock;
    if (local > last_local_second) local = last_local_second;
    clock.day = (int32_t)(local / SECONDS_DAY);
    clock.minute = (int32_t)(local % SECONDS_DAY / SECONDS_MINUTE);
    return clock;
}

static void calendar_view_put_clock(rows *builder, int32_t minute) {
    char shown[CLOCK_BYTES];
    calendar_view_digits(shown, minute / MINUTES_HOUR, FIELD_DIGITS);
    shown[CLOCK_COLON_AT] = ':';
    calendar_view_digits(shown + CLOCK_MINUTE_AT, minute % MINUTES_HOUR, FIELD_DIGITS);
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
