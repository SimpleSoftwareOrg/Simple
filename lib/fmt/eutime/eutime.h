#ifndef EUTIME_H
#define EUTIME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    EUTIME_DAY_TEXT_BYTES = 10,
    EUTIME_HOUR_MINUTE_TEXT_BYTES = 5,
    EUTIME_CLOCK_TEXT_BYTES = 8,
    EUTIME_STAMP_TEXT_BYTES = 19,
    EUTIME_NIGHT_STARTS_AT_S = 43200
};

typedef struct eutime_date {
    int32_t year;
    int32_t month;
    int32_t day;
} eutime_date;

typedef struct eutime_stamp {
    eutime_date date;
    int32_t hour;
    int32_t minute;
    int32_t second;
} eutime_stamp;

/* A day before the year 1 or after the year 9999 gives the first or the last day of these. */
__attribute__((warn_unused_result)) eutime_date eutime_date_of_day(int32_t day);

/* False, and *day as it was, when there is no such date in the years 1 to 9999. */
__attribute__((warn_unused_result)) bool eutime_day_of_date(eutime_date date, int32_t *day);

/* Reads the numbers at the start of a text like 2026-12-30T22:14:05+02:00. It judges only the signs between them and not the one
 * after the date: a month 13 or a second 61 is for the caller to refuse. */
__attribute__((warn_unused_result)) bool eutime_stamp_read(core_str_t text, eutime_stamp *stamp);

__attribute__((warn_unused_result)) bool eutime_day_second_read(core_str_t text, int32_t *day, int32_t *second_of_day);

/* The second of a text like 2026-12-30T22:14:05Z; +0200 or +02:00 may stand in the place of the Z. False, and *utc as it was, for
 * every other text, for a year before 1970 or after 2199, and for the second 60. */
__attribute__((warn_unused_result)) bool eutime_utc_read(core_str_t text, int64_t *utc);

/* 0 when there is no such month. */
__attribute__((warn_unused_result)) int32_t eutime_days_in_month(int32_t year, int32_t month);

__attribute__((warn_unused_result)) int32_t eutime_offset_s(int64_t utc, int32_t base_offset_s);

__attribute__((warn_unused_result)) int32_t eutime_local_day(int64_t utc, int32_t base_offset_s);

__attribute__((warn_unused_result)) int32_t eutime_night(int64_t utc, int32_t base_offset_s);

__attribute__((warn_unused_result)) int64_t eutime_night_start_utc(int32_t night, int32_t base_offset_s);

__attribute__((warn_unused_result)) int64_t eutime_local_to_utc(int32_t day, int32_t second_of_day, int32_t base_offset_s);

__attribute__((warn_unused_result)) bool eutime_day_from_text(core_str_t text, int32_t *day);

__attribute__((warn_unused_result)) size_t eutime_day_to_text(int32_t day, char *out, size_t cap);

__attribute__((warn_unused_result)) size_t eutime_clock_to_text(int32_t second_of_day, char *out, size_t cap);

__attribute__((warn_unused_result)) int32_t eutime_month_first(int32_t day);

__attribute__((warn_unused_result)) int32_t eutime_month_next(int32_t month_first);

__attribute__((warn_unused_result)) int32_t eutime_month_days(int32_t month_first);

__attribute__((warn_unused_result)) int32_t eutime_weekday(int32_t day);

__attribute__((warn_unused_result)) int32_t eutime_week_monday(int32_t day);

__attribute__((warn_unused_result)) bool eutime_month_from_text(core_str_t text, int32_t *month_first);

__attribute__((warn_unused_result)) size_t eutime_month_to_text(int32_t month_first, char *out, size_t cap);
#endif
