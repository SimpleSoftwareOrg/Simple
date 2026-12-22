#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_zone/posting_zone.h"

enum {
    DAYS_PER_WEEK = 7,
    EPOCH_SUNDAY_OFFSET = 4,
    MONTHS_PER_YEAR = 12,
    LAST_HOUR = 23
};

static const int64_t MAX_UTC = ((int64_t)POSTING_ZONE_LAST_DAY + 1) * POSTING_ZONE_SECONDS_PER_DAY - 1;

static uint8_t posting_zone_clamp_u8(int64_t value) {
    uint64_t safe = value < 0 ? 0u : (value > UINT8_MAX ? (uint64_t)UINT8_MAX : (uint64_t)value);
    uint8_t out = 0;
    memcpy(&out, &safe, 1);
    return out;
}

static uint16_t posting_zone_clamp_u16(int64_t value) {
    uint64_t safe = value < 0 ? 0u : (value > UINT16_MAX ? (uint64_t)UINT16_MAX : (uint64_t)value);
    uint16_t out = 0;
    memcpy(&out, &safe, 2);
    return out;
}

static int32_t posting_zone_clamp_i32(int64_t value) {
    if (value < INT32_MIN) {
        return INT32_MIN;
    }
    if (value > INT32_MAX) {
        return INT32_MAX;
    }
    if (value == INT32_MIN) {
        return INT32_MIN;
    }
    uint64_t mag = (value >= 0 ? (uint64_t)value : (uint64_t)(-value)) & UINT32_MAX;
    uint32_t low = 0;
    int32_t res = 0;
    memcpy(&low, &mag, 4);
    memcpy(&res, &low, 4);
    return value >= 0 ? res : -res;
}

static bool posting_zone_offset_ok(int32_t offset_s) {
    return offset_s >= -POSTING_ZONE_OFFSET_LIMIT_S && offset_s <= POSTING_ZONE_OFFSET_LIMIT_S;
}

static bool posting_zone_switch_valid(uint8_t month, uint8_t hour_utc) {
    return month >= 1 && month <= MONTHS_PER_YEAR && hour_utc <= LAST_HOUR;
}

static bool posting_zone_dst_valid(const posting_zone_setting *zone) {
    if (zone->dst_start_month == 0 && zone->dst_end_month == 0) {
        return zone->std_offset_s == zone->dst_offset_s && zone->dst_start_hour_utc == 0 &&
               zone->dst_end_hour_utc == 0;
    }
    if (!posting_zone_switch_valid(zone->dst_start_month, zone->dst_start_hour_utc)) {
        return false;
    }
    if (!posting_zone_switch_valid(zone->dst_end_month, zone->dst_end_hour_utc)) {
        return false;
    }
    return zone->dst_start_month != zone->dst_end_month;
}

static bool posting_zone_reserved_clear(const posting_zone_setting *zone) {
    for (size_t index = 0; index < sizeof zone->reserved; index++) {
        if (zone->reserved[index] != 0) {
            return false;
        }
    }
    return true;
}

bool posting_zone_valid(const posting_zone_setting *zone) {
    if (zone == NULL || !posting_zone_offset_ok(zone->std_offset_s) || !posting_zone_offset_ok(zone->dst_offset_s)) {
        return false;
    }
    if (!posting_zone_reserved_clear(zone)) {
        return false;
    }
    return posting_zone_dst_valid(zone);
}

static int64_t posting_zone_last_sunday_utc(int32_t year, uint8_t month, uint8_t hour_utc) {
    uint8_t last_date = posting_zone_month_days(year, month);
    int32_t last_day = posting_zone_day_from_civil(year, month, last_date);
    int32_t sunday_offset = (last_day + EPOCH_SUNDAY_OFFSET) % DAYS_PER_WEEK;
    int32_t sunday_day = last_day - sunday_offset;
    return (int64_t)sunday_day * POSTING_ZONE_SECONDS_PER_DAY + (int64_t)hour_utc * POSTING_ZONE_SECONDS_PER_HOUR;
}

static bool posting_zone_in_window(int64_t clamped, int64_t start_utc, int64_t end_utc) {
    if (start_utc < end_utc) {
        return clamped >= start_utc && clamped < end_utc;
    }
    return clamped >= start_utc || clamped < end_utc;
}

bool posting_zone_is_dst(const posting_zone_setting *zone, int64_t utc) {
    int64_t clamped = utc < 0 ? 0 : (utc > MAX_UTC ? MAX_UTC : utc);
    int32_t year = 0;
    uint8_t month = 0;
    uint8_t day = 0;
    int64_t start_utc;
    int64_t end_utc;
    if (!posting_zone_valid(zone) || zone->std_offset_s == zone->dst_offset_s || zone->dst_start_month == 0) {
        return false;
    }
    posting_zone_civil_from_day(posting_zone_clamp_i32(clamped / POSTING_ZONE_SECONDS_PER_DAY), &year, &month, &day);
    start_utc = posting_zone_last_sunday_utc(year, zone->dst_start_month, zone->dst_start_hour_utc);
    end_utc = posting_zone_last_sunday_utc(year, zone->dst_end_month, zone->dst_end_hour_utc);
    return posting_zone_in_window(clamped, start_utc, end_utc);
}

int32_t posting_zone_offset_s(const posting_zone_setting *zone, int64_t utc) {
    if (!posting_zone_valid(zone)) {
        return 0;
    }
    return posting_zone_is_dst(zone, utc) ? zone->dst_offset_s : zone->std_offset_s;
}

static bool posting_zone_fill_date(int64_t local_sec, post_local_date *dest) {
    int64_t local_day = posting_zone_floor_div(local_sec, POSTING_ZONE_SECONDS_PER_DAY);
    int64_t sec_of_day;
    int32_t year = 0;
    if (local_day < 0 || local_day > POSTING_ZONE_LAST_DAY) {
        return false;
    }
    sec_of_day = local_sec - local_day * POSTING_ZONE_SECONDS_PER_DAY;
    posting_zone_civil_from_day(posting_zone_clamp_i32(local_day), &year, &dest->month, &dest->day);
    if (year < POSTING_ZONE_FIRST_YEAR || year > POSTING_ZONE_LAST_YEAR) {
        return false;
    }
    dest->year = posting_zone_clamp_u16(year);
    dest->hour = posting_zone_clamp_u8(sec_of_day / POSTING_ZONE_SECONDS_PER_HOUR);
    dest->minute = posting_zone_clamp_u8((sec_of_day % POSTING_ZONE_SECONDS_PER_HOUR) / POSTING_ZONE_SECONDS_PER_MINUTE);
    dest->weekday = posting_zone_weekday(posting_zone_clamp_i32(local_day));
    dest->reserved = 0;
    return true;
}

bool posting_zone_local_date(const posting_zone_setting *zone, int64_t utc, post_local_date *dest) {
    int32_t offset = posting_zone_offset_s(zone, utc);
    if (dest == NULL) {
        return false;
    }
    if ((offset > 0 && utc > INT64_MAX - offset) || (offset < 0 && utc < INT64_MIN - offset)) {
        return false;
    }
    return posting_zone_fill_date(utc + offset, dest);
}
