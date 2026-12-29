#ifndef SYSTEMS_VENUE_STAFF_WORKTIME_TESTS_WORKTIME_KIT_H
#define SYSTEMS_VENUE_STAFF_WORKTIME_TESTS_WORKTIME_KIT_H

#include <stdint.h>

#include "systems/venue/staff/worktime/worktime.h"

enum { WORKTIME_KIT_DAY_S = 86400, WORKTIME_KIT_DAILY = 240 };

__attribute__((warn_unused_result)) int32_t worktime_kit_day(const char *text);
__attribute__((warn_unused_result)) int64_t worktime_kit_at(const char *day, int32_t minute);
__attribute__((warn_unused_result)) staff_contract worktime_kit_contract(const char *start_day);
__attribute__((warn_unused_result)) staff_contract worktime_kit_summarised(const char *start_day, const char *period_first);

#endif
