#ifndef SYSTEMS_POSTING_SHARED_POSTING_ZONE_POSTING_ZONE_H
#define SYSTEMS_POSTING_SHARED_POSTING_ZONE_POSTING_ZONE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/post/post.h"

enum {
    POSTING_ZONE_OFFSET_LIMIT_S = 64800,
    POSTING_ZONE_SECONDS_PER_DAY = 86400,
    POSTING_ZONE_SECONDS_PER_HOUR = 3600,
    POSTING_ZONE_SECONDS_PER_MINUTE = 60,
    POSTING_ZONE_LAST_DAY = 84005,
    POSTING_ZONE_FIRST_YEAR = 1970,
    POSTING_ZONE_LAST_YEAR = 2199
};

typedef struct posting_zone_setting {
    int32_t std_offset_s;
    int32_t dst_offset_s;
    uint8_t dst_start_month;
    uint8_t dst_start_hour_utc;
    uint8_t dst_end_month;
    uint8_t dst_end_hour_utc;
    uint8_t reserved[4];
} posting_zone_setting;

_Static_assert(sizeof(posting_zone_setting) == 16, "posting_zone_setting is 16 bytes");

__attribute__((warn_unused_result)) bool posting_zone_valid(const posting_zone_setting *zone);
__attribute__((warn_unused_result)) bool posting_zone_is_dst(const posting_zone_setting *zone, int64_t utc);
__attribute__((warn_unused_result)) int32_t posting_zone_offset_s(const posting_zone_setting *zone, int64_t utc);
__attribute__((warn_unused_result)) bool posting_zone_local_date(const posting_zone_setting *zone, int64_t utc, post_local_date *out);

__attribute__((warn_unused_result)) int64_t posting_zone_floor_div(int64_t numerator, int64_t denominator);
__attribute__((warn_unused_result)) uint8_t posting_zone_weekday(int32_t local_day);
__attribute__((warn_unused_result)) uint8_t posting_zone_month_days(int32_t year, uint8_t month);
/* For the years 1 to 9999: a month that is none gives a day long before them. A day behind the end of its month goes on in the next. */
__attribute__((warn_unused_result)) int32_t posting_zone_day_from_civil(int32_t year, uint8_t month, uint8_t day);
/* A day before the year 1 or after the year 9999 gives the first or the last day of these. */
void posting_zone_civil_from_day(int32_t local_day, int32_t *year, uint8_t *month, uint8_t *day);

#endif
