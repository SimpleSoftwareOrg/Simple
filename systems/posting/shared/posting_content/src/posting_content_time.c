#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

enum {
    DAYS_PER_WEEK = 7,
    EPOCH_SUNDAY_OFFSET = 4,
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
    MONTH_CYCLE_DAYS = 153,
    MONTH_CYCLE_COUNT = 5,
    MONTH_CYCLE_ROUND = 2
};

static const int64_t MAX_UTC = ((int64_t)PC_LAST_DAY + 1) * PC_SECONDS_PER_DAY - 1;

static uint8_t clamp_u8(int64_t value) {
    uint64_t safe = value < 0 ? 0u : (value > UINT8_MAX ? (uint64_t)UINT8_MAX : (uint64_t)value);
    uint8_t out = 0;
    memcpy(&out, &safe, 1);
    return out;
}

static uint16_t clamp_u16(int64_t value) {
    uint64_t safe = value < 0 ? 0u : (value > UINT16_MAX ? (uint64_t)UINT16_MAX : (uint64_t)value);
    uint16_t out = 0;
    memcpy(&out, &safe, 2);
    return out;
}

static int32_t clamp_i32(int64_t value) {
    if (value < INT32_MIN) return INT32_MIN;
    if (value > INT32_MAX) return INT32_MAX;
    if (value == INT32_MIN) return INT32_MIN;
    uint64_t mag = (value >= 0 ? (uint64_t)value : (uint64_t)(-value)) & UINT32_MAX;
    uint32_t low = 0;
    int32_t res = 0;
    memcpy(&low, &mag, 4);
    memcpy(&res, &low, 4);
    return value >= 0 ? res : -res;
}

static int64_t floor_div(int64_t numerator, int64_t denominator) {
    int64_t quotient = numerator / denominator;
    int64_t remainder = numerator % denominator;
    if (remainder != 0 && (remainder < 0) != (denominator < 0)) return quotient - 1;
    return quotient;
}

static bool is_leap_year(int32_t year) {
    if (year % 400 == 0) return true;
    if (year % 100 == 0) return false;
    return (year % 4) == 0;
}

static uint8_t month_days(int32_t year, uint8_t month) {
    static const uint8_t lengths[MONTHS_PER_YEAR] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > MONTHS_PER_YEAR) return 31;
    if (month == FEBRUARY && is_leap_year(year)) return LEAP_FEBRUARY_DAYS;
    return lengths[month - 1u];
}

static int32_t day_from_civil(int32_t year, uint8_t month, uint8_t day) {
    int32_t adj_year = month <= FEBRUARY ? year - 1 : year;
    int32_t era = adj_year / 400;
    int32_t year_of_era = adj_year - era * 400;
    int32_t shifted = month > FEBRUARY ? (int32_t)month - MARCH : (int32_t)month + 9;
    int32_t day_of_year = (MONTH_CYCLE_DAYS * shifted + MONTH_CYCLE_ROUND) / MONTH_CYCLE_COUNT + (int32_t)day - 1;
    int32_t day_of_era = year_of_era * DAYS_PER_YEAR + year_of_era / 4 - year_of_era / 100 + day_of_year;
    return era * DAYS_PER_ERA + day_of_era - DAYS_TO_EPOCH;
}

static void civil_from_day(int32_t local_day, int32_t *year, uint8_t *month, uint8_t *day) {
    int32_t zero_day = local_day + DAYS_TO_EPOCH;
    int32_t era = zero_day / DAYS_PER_ERA;
    int32_t day_of_era = zero_day - era * DAYS_PER_ERA;
    int32_t year_of_era = (day_of_era - day_of_era / DAYS_PER_FOUR_YEARS + day_of_era / DAYS_PER_CENTURY -
                           day_of_era / LAST_DAY_OF_ERA) / DAYS_PER_YEAR;
    int32_t day_of_year = day_of_era - (DAYS_PER_YEAR * year_of_era + year_of_era / 4 - year_of_era / 100);
    int32_t shifted = (MONTH_CYCLE_COUNT * day_of_year + MONTH_CYCLE_ROUND) / MONTH_CYCLE_DAYS;
    int32_t civil_day = day_of_year - (MONTH_CYCLE_DAYS * shifted + MONTH_CYCLE_ROUND) / MONTH_CYCLE_COUNT + 1;
    int32_t civil_month = shifted < 10 ? shifted + MARCH : shifted - 9;
    *day = clamp_u8(civil_day);
    *month = clamp_u8(civil_month);
    *year = year_of_era + era * 400 + (civil_month <= FEBRUARY ? 1 : 0);
}

static bool offset_ok(int32_t offset_s) {
    return offset_s >= -PC_OFFSET_LIMIT_S && offset_s <= PC_OFFSET_LIMIT_S;
}

static bool switch_valid(uint8_t month, uint8_t hour_utc) {
    return month >= 1 && month <= MONTHS_PER_YEAR && hour_utc <= 23;
}

static bool zone_dst_valid(const editorial_rule_zone_set *zone) {
    if (zone->dst_start_month == 0 && zone->dst_end_month == 0) {
        return zone->std_offset_s == zone->dst_offset_s && zone->dst_start_hour_utc == 0 &&
               zone->dst_end_hour_utc == 0;
    }
    if (!switch_valid(zone->dst_start_month, zone->dst_start_hour_utc)) return false;
    if (!switch_valid(zone->dst_end_month, zone->dst_end_hour_utc)) return false;
    return zone->dst_start_month != zone->dst_end_month;
}

bool pc_zone_valid(const editorial_rule_zone_set *zone) {
    if (zone == NULL || !offset_ok(zone->std_offset_s) || !offset_ok(zone->dst_offset_s)) return false;
    if (!pc_all_zero(zone->reserved, sizeof zone->reserved)) return false;
    return zone_dst_valid(zone);
}

static int64_t last_sunday_utc(int32_t year, uint8_t month, uint8_t hour_utc) {
    uint8_t last_date = month_days(year, month);
    int32_t last_day = day_from_civil(year, month, last_date);
    int32_t sunday_offset = (last_day + EPOCH_SUNDAY_OFFSET) % DAYS_PER_WEEK;
    int32_t sunday_day = last_day - sunday_offset;
    return (int64_t)sunday_day * PC_SECONDS_PER_DAY + (int64_t)hour_utc * PC_SECONDS_PER_HOUR;
}

static bool in_dst_window(int64_t clamped, int64_t start_utc, int64_t end_utc) {
    if (start_utc < end_utc) return clamped >= start_utc && clamped < end_utc;
    return clamped >= start_utc || clamped < end_utc;
}

int32_t pc_zone_offset_s(const editorial_rule_zone_set *zone, int64_t utc) {
    int64_t clamped = utc < 0 ? 0 : (utc > MAX_UTC ? MAX_UTC : utc);
    int32_t year = 0;
    uint8_t month = 0;
    uint8_t day = 0;
    int64_t start_utc;
    int64_t end_utc;
    if (!pc_zone_valid(zone)) return 0;
    if (zone->std_offset_s == zone->dst_offset_s || zone->dst_start_month == 0) return zone->std_offset_s;
    civil_from_day(clamp_i32(clamped / PC_SECONDS_PER_DAY), &year, &month, &day);
    start_utc = last_sunday_utc(year, zone->dst_start_month, zone->dst_start_hour_utc);
    end_utc = last_sunday_utc(year, zone->dst_end_month, zone->dst_end_hour_utc);
    return in_dst_window(clamped, start_utc, end_utc) ? zone->dst_offset_s : zone->std_offset_s;
}

static bool fill_local_date(int64_t local_sec, post_local_date *dest) {
    int64_t local_day = floor_div(local_sec, PC_SECONDS_PER_DAY);
    int64_t sec_of_day;
    int32_t year = 0;
    if (local_day < 0 || local_day > PC_LAST_DAY) return false;
    sec_of_day = local_sec - local_day * PC_SECONDS_PER_DAY;
    civil_from_day(clamp_i32(local_day), &year, &dest->month, &dest->day);
    if (year < PC_FIRST_YEAR || year > PC_LAST_YEAR) return false;
    dest->year = clamp_u16(year);
    dest->hour = clamp_u8(sec_of_day / PC_SECONDS_PER_HOUR);
    dest->minute = clamp_u8((sec_of_day % PC_SECONDS_PER_HOUR) / PC_SECONDS_PER_MINUTE);
    dest->weekday = clamp_u8((local_day + EPOCH_MONDAY_OFFSET) % DAYS_PER_WEEK);
    dest->reserved = 0;
    return true;
}

bool pc_utc_to_local_date(const editorial_rule_zone_set *zone, int64_t utc, post_local_date *dest) {
    int32_t offset = pc_zone_offset_s(zone, utc);
    if (dest == NULL) return false;
    if ((offset > 0 && utc > INT64_MAX - offset) || (offset < 0 && utc < INT64_MIN - offset)) return false;
    return fill_local_date(utc + offset, dest);
}
