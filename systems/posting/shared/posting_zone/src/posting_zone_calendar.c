#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_zone/posting_zone.h"

enum {
    DAYS_PER_WEEK = 7,
    EPOCH_MONDAY_OFFSET = 3,
    DAYS_TO_EPOCH = 719468,
    DAYS_PER_ERA = 146097,
    DAYS_PER_YEAR = 365,
    DAYS_PER_FOUR_YEARS = 1460,
    DAYS_PER_CENTURY = 36524,
    LAST_DAY_OF_ERA = 146096,
    MONTHS_PER_YEAR = 12,
    FEBRUARY = 2,
    MARCH = 3,
    LEAP_FEBRUARY_DAYS = 29,
    LONGEST_MONTH_DAYS = 31,
    MONTH_CYCLE_DAYS = 153,
    MONTH_CYCLE_COUNT = 5,
    MONTH_CYCLE_ROUND = 2
};

static uint8_t posting_zone_clamp_day_part(int64_t value) {
    uint64_t safe = value < 0 ? 0u : (value > UINT8_MAX ? (uint64_t)UINT8_MAX : (uint64_t)value);
    uint8_t out = 0;
    memcpy(&out, &safe, 1);
    return out;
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

static bool posting_zone_leap_year(int32_t year) {
    if (year % 400 == 0) {
        return true;
    }
    if (year % 100 == 0) {
        return false;
    }
    return (year % 4) == 0;
}

uint8_t posting_zone_month_days(int32_t year, uint8_t month) {
    static const uint8_t lengths[MONTHS_PER_YEAR] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > MONTHS_PER_YEAR) {
        return LONGEST_MONTH_DAYS;
    }
    if (month == FEBRUARY && posting_zone_leap_year(year)) {
        return LEAP_FEBRUARY_DAYS;
    }
    return lengths[month - 1u];
}

int32_t posting_zone_day_from_civil(int32_t year, uint8_t month, uint8_t day) {
    int32_t adj_year = month <= FEBRUARY ? year - 1 : year;
    int32_t era = adj_year / 400;
    int32_t year_of_era = adj_year - era * 400;
    int32_t shifted = month > FEBRUARY ? (int32_t)month - MARCH : (int32_t)month + 9;
    int32_t day_of_year = (MONTH_CYCLE_DAYS * shifted + MONTH_CYCLE_ROUND) / MONTH_CYCLE_COUNT + (int32_t)day - 1;
    int32_t day_of_era = year_of_era * DAYS_PER_YEAR + year_of_era / 4 - year_of_era / 100 + day_of_year;
    return era * DAYS_PER_ERA + day_of_era - DAYS_TO_EPOCH;
}

void posting_zone_civil_from_day(int32_t local_day, int32_t *year, uint8_t *month, uint8_t *day) {
    int32_t zero_day = local_day + DAYS_TO_EPOCH;
    int32_t era = zero_day / DAYS_PER_ERA;
    int32_t day_of_era = zero_day - era * DAYS_PER_ERA;
    int32_t year_of_era = (day_of_era - day_of_era / DAYS_PER_FOUR_YEARS + day_of_era / DAYS_PER_CENTURY -
                           day_of_era / LAST_DAY_OF_ERA) / DAYS_PER_YEAR;
    int32_t day_of_year = day_of_era - (DAYS_PER_YEAR * year_of_era + year_of_era / 4 - year_of_era / 100);
    int32_t shifted = (MONTH_CYCLE_COUNT * day_of_year + MONTH_CYCLE_ROUND) / MONTH_CYCLE_DAYS;
    int32_t civil_day = day_of_year - (MONTH_CYCLE_DAYS * shifted + MONTH_CYCLE_ROUND) / MONTH_CYCLE_COUNT + 1;
    int32_t civil_month = shifted < 10 ? shifted + MARCH : shifted - 9;
    *day = posting_zone_clamp_day_part(civil_day);
    *month = posting_zone_clamp_day_part(civil_month);
    *year = year_of_era + era * 400 + (civil_month <= FEBRUARY ? 1 : 0);
}
