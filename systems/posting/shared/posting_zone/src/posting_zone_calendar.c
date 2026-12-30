#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

enum {
    DAYS_PER_WEEK = 7,
    EPOCH_MONDAY_OFFSET = 3,
    LONGEST_MONTH_DAYS = 31,
    DAY_OF_NO_DATE = -719559
};

static uint8_t posting_zone_clamp_day_part(int64_t value) {
    return value < 0 ? 0 : core_at_most_u8((uint64_t)value, UINT8_MAX);
}

int64_t posting_zone_floor_div(int64_t numerator, int64_t denominator) {
    int64_t quotient = numerator / denominator;
    int64_t remainder = numerator % denominator;
    if (remainder != 0 && (remainder < 0) != (denominator < 0)) {
        return quotient - 1;
    }
    return quotient;
}

uint8_t posting_zone_weekday(int32_t local_day) {
    int64_t shifted = (int64_t)local_day + EPOCH_MONDAY_OFFSET;
    int64_t rest = shifted % DAYS_PER_WEEK;
    if (rest < 0) {
        rest += DAYS_PER_WEEK;
    }
    return posting_zone_clamp_day_part(rest);
}

uint8_t posting_zone_month_days(int32_t year, uint8_t month) {
    int32_t days = eutime_days_in_month(year, month);
    return days == 0 ? LONGEST_MONTH_DAYS : posting_zone_clamp_day_part(days);
}

int32_t posting_zone_day_from_civil(int32_t year, uint8_t month, uint8_t day) {
    int32_t first = 0;
    if (!eutime_day_of_date((eutime_date){.year = year, .month = month, .day = 1}, &first)) {
        return DAY_OF_NO_DATE;
    }
    return first + day - 1;
}

void posting_zone_civil_from_day(int32_t local_day, int32_t *year, uint8_t *month, uint8_t *day) {
    eutime_date date = eutime_date_of_day(local_day);
    *day = posting_zone_clamp_day_part(date.day);
    *month = posting_zone_clamp_day_part(date.month);
    *year = date.year;
}
