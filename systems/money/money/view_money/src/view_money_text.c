#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/units.h"
#include "systems/money/money/view_money/src/view_money_glue.h"

enum {
    LAST_DAY = 84005,
    SCALE_LIMIT_BITS = 53,
    WEEKDAY_SHORT = 3,
    WHOLE_IN_PERCENT = 100,
    TENTHS_PER_PERCENT = 10,
    WHOLE_IN_TENTHS = WHOLE_IN_PERCENT * TENTHS_PER_PERCENT
};

static const char *const weekday_names[] = {"Thursday", "Friday", "Saturday", "Sunday",
                                            "Monday",   "Tuesday", "Wednesday"};

enum { WEEKDAYS = sizeof weekday_names / sizeof weekday_names[0] };

int64_t view_money_seconds_of(int64_t time_us) {
    if (time_us == INT64_MIN) return 0;
    return time_us / CORE_MICROS_PER_SECOND;
}

int64_t view_money_add(int64_t left, int64_t right) {
    if (right > 0 && left > INT64_MAX - right) return INT64_MAX;
    if (right < 0 && left < INT64_MIN - right) return INT64_MIN;
    return left + right;
}

int64_t view_money_subtract(int64_t left, int64_t right) {
    if (right < 0 && left > INT64_MAX + right) return INT64_MAX;
    if (right > 0 && left < INT64_MIN + right) return INT64_MIN;
    return left - right;
}

static uint64_t magnitude(int64_t value) {
    return value < 0 ? (uint64_t)0 - (uint64_t)value : (uint64_t)value;
}

static const uint64_t view_money_round_half = 2u;

static uint64_t rounded_tenths(uint64_t part, uint64_t whole) {
    uint64_t quotient;
    uint64_t rest;
    uint64_t tenths;
    while (whole >> SCALE_LIMIT_BITS != 0u) {
        part >>= 1;
        whole >>= 1;
    }
    quotient = part / whole;
    rest = part % whole;
    if (quotient >= UINT64_MAX / WHOLE_IN_TENTHS - 1u) return UINT64_MAX / WHOLE_IN_PERCENT;
    tenths = quotient * WHOLE_IN_TENTHS + (rest * WHOLE_IN_TENTHS) / whole;
    if (((rest * WHOLE_IN_TENTHS) % whole) * view_money_round_half >= whole) tenths++;
    return tenths;
}

void view_money_put_percent(rows *builder, int64_t difference, int64_t expected) {
    uint64_t tenths;
    if (expected <= 0) {
        rows_literal(builder, "n/a");
        return;
    }
    tenths = rounded_tenths(magnitude(difference), (uint64_t)expected);
    rows_literal(builder, difference < 0 ? "-" : "+");
    rows_unsigned(builder, VIEW_MONEY_KEY_PERCENT, tenths / TENTHS_PER_PERCENT);
    rows_literal(builder, ".");
    rows_unsigned(builder, VIEW_MONEY_KEY_PERCENT, tenths % TENTHS_PER_PERCENT);
    rows_literal(builder, "%");
}

static int32_t clamped_day(int32_t night) {
    if (night < 0) return 0;
    return night > LAST_DAY ? LAST_DAY : night;
}

void view_money_put_weekday(rows *builder, int32_t night, bool full_name) {
    const char *name = weekday_names[(clamped_day(night) % WEEKDAYS + WEEKDAYS) % WEEKDAYS];
    rows_text(builder, VIEW_MONEY_KEY_WEEKDAY, (core_str_t){name, full_name ? strlen(name) : WEEKDAY_SHORT});
}

void view_money_put_local_time(rows *builder, int64_t utc) {
    int64_t last = (int64_t)LAST_DAY * CORE_SECONDS_PER_DAY;
    words_put_time(builder, VIEW_MONEY_KEY_TIME, utc > last ? last : utc, MONEY_VENUE_UTC_OFFSET_S);
}

void view_money_put_event_name(rows *builder, const money_venue_event *event) {
    size_t length = 0;
    while (length < VIEW_MONEY_NAME_BYTES && event->name[length] != '\0') length++;
    if (length == 0) {
        rows_literal(builder, "(no name)");
        return;
    }
    rows_text(builder, VIEW_MONEY_KEY_NAME, (core_str_t){event->name, length});
}
