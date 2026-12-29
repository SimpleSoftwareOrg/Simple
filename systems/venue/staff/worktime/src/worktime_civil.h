#ifndef SYSTEMS_VENUE_STAFF_WORKTIME_SRC_WORKTIME_CIVIL_H
#define SYSTEMS_VENUE_STAFF_WORKTIME_SRC_WORKTIME_CIVIL_H

#include <stdint.h>

__attribute__((warn_unused_result)) int32_t worktime_civil_day(int32_t year, int32_t month, int32_t day_of_month);
void worktime_civil_of(int32_t day, int32_t *year, int32_t *month, int32_t *day_of_month);

#endif
