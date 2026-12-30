#ifndef SYSTEMS_VENUE_STAFF_WORKTIME_WORKTIME_H
#define SYSTEMS_VENUE_STAFF_WORKTIME_WORKTIME_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/staff/catalog/staff_catalog.h"

enum {
    WORKTIME_BREAK_AFTER_MINUTES = 360,
    WORKTIME_SHIFT_MAX_MINUTES = 1440,
    WORKTIME_UTC_OFFSET_S = VENUE_CALENDAR_UTC_OFFSET_S
};

typedef struct worktime_minutes {
    int32_t worked;
    int32_t night;
    int32_t converted;
    int32_t reserved;
} worktime_minutes;

typedef struct worktime_range {
    int32_t from_day;
    int32_t to_day;
} worktime_range;

__attribute__((warn_unused_result)) bool worktime_day_ok(int32_t day);
__attribute__((warn_unused_result)) bool worktime_month_ok(int32_t month_day);
__attribute__((warn_unused_result)) bool worktime_public_holiday(int32_t day);
__attribute__((warn_unused_result)) bool worktime_shift_minutes(int64_t start_utc, int64_t end_utc, uint8_t break_minutes, worktime_minutes *out);
__attribute__((warn_unused_result)) int32_t worktime_last_day(const staff_contract *contract);
__attribute__((warn_unused_result)) bool worktime_summarised_on(const staff_contract *contract, int32_t day);
__attribute__((warn_unused_result)) int32_t worktime_norm_minutes(const staff_contract *contract, int32_t from_day, int32_t to_day);
__attribute__((warn_unused_result)) bool worktime_period(const staff_contract *contract, int32_t day, worktime_range *out);

#endif
