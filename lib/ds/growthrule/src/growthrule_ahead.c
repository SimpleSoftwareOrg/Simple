#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/growthrule/growthrule.h"

enum { MEDIAN_HALVES = 2 };

enum { DAY_HOURS = 24, DAY_LEAST_HOURS = 12, LEAST_HOURS = 48, LEAST_DAYS = 2, PARTS = 1000 };

static const int64_t no_day = -1;

static int64_t day_of(const uint32_t *hours, uint32_t *known) {
    int64_t sum = 0;
    uint32_t seen = 0;
    for (uint32_t index = 0; index < DAY_HOURS; index++) {
        if (hours[index] == GROWTHRULE_UNKNOWN) continue;
        sum += hours[index] < GROWTHRULE_BOOKED_MOST_MILLI ? hours[index] : GROWTHRULE_BOOKED_MOST_MILLI;
        seen++;
    }
    *known += seen;
    return seen >= DAY_LEAST_HOURS ? sum * PARTS / seen : no_day;
}

static bool put_days(growthrule_table *table, const growthrule_hours *hours) {
    uint32_t known = 0;
    uint32_t days = 0;
    for (uint32_t age = 0; age < GROWTHRULE_DAYS; age++) {
        uint32_t back = (age + 1u) * DAY_HOURS;
        table->days[age] = hours->count >= back ? day_of(hours->booked_milli + (hours->count - back), &known) : no_day;
        if (table->days[age] != no_day) days++;
    }
    return known >= LEAST_HOURS && days >= LEAST_DAYS;
}

static void put_sorted(growthrule_table *table, int64_t value) {
    uint32_t place = table->count;
    for (; place > 0 && table->sorted[place - 1u] > value; place--) table->sorted[place] = table->sorted[place - 1u];
    table->sorted[place] = value;
    table->count++;
}

static int64_t middle_of(const growthrule_table *table) {
    return table->sorted[(table->count - 1u) / MEDIAN_HALVES];
}

static int64_t middle_slope(growthrule_table *table) {
    table->count = 0;
    for (uint32_t older = 1; older < GROWTHRULE_DAYS; older++) {
        for (uint32_t newer = 0; newer < older; newer++) {
            int64_t apart = older - newer;
            if (table->days[older] == no_day || table->days[newer] == no_day) continue;
            put_sorted(table, (table->days[newer] - table->days[older]) / apart);
        }
    }
    return middle_of(table);
}

static int64_t level_now(growthrule_table *table, int64_t slope) {
    table->count = 0;
    for (uint32_t age = 0; age < GROWTHRULE_DAYS; age++) {
        if (table->days[age] != no_day) put_sorted(table, table->days[age] + slope * age);
    }
    return middle_of(table);
}

static uint64_t hours_until(int64_t full, int64_t level, int64_t slope) {
    if (level >= full) return 0;
    return slope > 0 ? (uint64_t)((full - level) * DAY_HOURS / slope) : GROWTHRULE_NEVER;
}

growthrule_ahead growthrule_ahead_of(growthrule_table *table, const growthrule_hours *hours) {
    growthrule_ahead ahead = {.hours_left = GROWTHRULE_NEVER};
    int64_t slope = 0;
    int64_t level = 0;
    if (!put_days(table, hours)) return ahead;
    slope = middle_slope(table);
    level = level_now(table, slope);
    ahead.hours_left = hours_until((int64_t)hours->full_milli * PARTS, level, slope);
    ahead.level_milli = level > 0 ? (uint64_t)(level / PARTS) : 0;
    ahead.verdict = ahead.hours_left < GROWTHRULE_SOON_HOURS ? GROWTHRULE_FULL_SOON : GROWTHRULE_ENOUGH;
    return ahead;
}
