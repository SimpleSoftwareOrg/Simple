#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/worktime/src/worktime_civil.h"

int32_t worktime_civil_day(int32_t year, int32_t month, int32_t day_of_month) {
    eutime_date date = {.year = year, .month = month, .day = day_of_month};
    int32_t day = 0;
    return eutime_day_of_date(date, &day) ? day : 0;
}
