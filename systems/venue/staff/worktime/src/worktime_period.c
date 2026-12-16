#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/worktime/src/worktime_civil.h"
#include "systems/venue/staff/worktime/worktime.h"

enum { MONTHS_PER_YEAR = 12, WEEK_DAYS = 7, SATURDAY = 5 };

bool worktime_day_ok(int32_t day) {
    return day >= STAFF_DAY_MIN && day <= STAFF_DAY_MAX;
}

bool worktime_month_ok(int32_t month_day) {
    return worktime_day_ok(month_day) && eutime_month_first(month_day) == month_day;
}

int32_t worktime_last_day(const staff_contract *contract) {
    return contract->end_day == 0 ? STAFF_DAY_MAX : contract->end_day;
}

bool worktime_summarised_on(const staff_contract *contract, int32_t day) {
    if (contract->reference_months == 0 || contract->reference_months > STAFF_REFERENCE_MONTHS_MAX) return false;
    return worktime_month_ok(contract->period_start_day) && day >= contract->period_start_day;
}

static bool working_day(int32_t day) {
    return eutime_weekday(day) < SATURDAY && !worktime_public_holiday(day);
}

int32_t worktime_norm_minutes(const staff_contract *contract, int32_t from_day, int32_t to_day) {
    int32_t first;
    int32_t last;
    int32_t days = 0;
    if (contract == NULL || !worktime_day_ok(from_day) || !worktime_day_ok(to_day)) return 0;
    first = from_day > contract->start_day ? from_day : contract->start_day;
    last = to_day < worktime_last_day(contract) ? to_day : worktime_last_day(contract);
    for (int32_t day = first; day <= last; day++) {
        if (working_day(day)) days++;
    }
    return days * (int32_t)contract->daily_minutes;
}

static int32_t month_index(int32_t day) {
    int32_t year;
    int32_t month;
    int32_t day_of_month;
    worktime_civil_of(day, &year, &month, &day_of_month);
    return year * MONTHS_PER_YEAR + month - 1;
}

static int32_t first_of_month_index(int32_t index) {
    return worktime_civil_day(index / MONTHS_PER_YEAR, index % MONTHS_PER_YEAR + 1, 1);
}

static void summarised_period(const staff_contract *contract, int32_t day, worktime_range *result) {
    int32_t start = month_index(contract->period_start_day);
    int32_t step = contract->reference_months;
    int32_t first = start + (month_index(day) - start) / step * step;
    result->from_day = first_of_month_index(first);
    result->to_day = first_of_month_index(first + step) - 1;
}

bool worktime_period(const staff_contract *contract, int32_t day, worktime_range *result) {
    if (contract == NULL || result == NULL || !worktime_day_ok(day)) return false;
    if (worktime_summarised_on(contract, day)) {
        summarised_period(contract, day, result);
        return true;
    }
    result->from_day = eutime_week_monday(day);
    result->to_day = result->from_day + WEEK_DAYS - 1;
    return true;
}
