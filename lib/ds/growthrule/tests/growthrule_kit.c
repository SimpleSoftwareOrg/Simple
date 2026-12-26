#include "lib/ds/growthrule/tests/growthrule_kit.h"

#include <string.h>

enum { MINUTES = 60, ASKED_MS = 36000000, BOOKED = 600, DAY = 24, FULL = 1000 };

typedef struct plain_days {
    int64_t values[GROWTHRULE_DAYS];
    uint32_t ages[GROWTHRULE_DAYS];
    uint32_t count;
    uint32_t known;
} plain_days;

static growthrule_waits g_rows[GROWTHRULE_KIT_ROWS];
static growthrule_hour g_hour;
static uint32_t g_figures[GROWTHRULE_KIT_HOURS];
static growthrule_hours g_hours;

growthrule_hour *growthrule_kit_hour(uint32_t first_jobs, uint64_t first_wait_ms, uint32_t more_jobs, uint64_t more_wait_ms) {
    memset(g_rows, 0, sizeof g_rows);
    g_hour = (growthrule_hour){.minutes = g_rows, .count = MINUTES, .booked_milli = BOOKED};
    for (uint32_t number = 0; number < first_jobs + more_jobs; number++) {
        uint64_t wait_ms = number < first_jobs ? first_wait_ms : more_wait_ms;
        growthrule_job job = {.asked_ms = ASKED_MS, .started_ms = ASKED_MS + wait_ms, .fits_empty = true};
        growthrule_add_job(&g_rows[number % MINUTES], &job, 0);
    }
    return &g_hour;
}

growthrule_waits *growthrule_kit_rows(void) {
    return g_rows;
}

growthrule_hours *growthrule_kit_days(const uint32_t *days, uint32_t count) {
    for (uint32_t hour = 0; hour < count * DAY; hour++) g_figures[hour] = days[hour / DAY];
    g_hours = (growthrule_hours){g_figures, count * DAY, FULL};
    return &g_hours;
}

uint32_t *growthrule_kit_figures(void) {
    return g_figures;
}

static uint64_t cut(unsigned __int128 value) {
    return value > UINT64_MAX ? UINT64_MAX : value & UINT64_MAX;
}

static growthrule_waits plain_sum(const growthrule_rule *rule, const growthrule_hour *hour) {
    unsigned __int128 jobs = hour->waiting.jobs;
    unsigned __int128 wait = hour->waiting.wait_ms;
    growthrule_waits sum = {0};
    for (uint32_t minute = 0; minute < rule->minutes; minute++) {
        jobs += hour->minutes[minute].jobs;
        wait += hour->minutes[minute].wait_ms;
    }
    for (uint32_t index = 0; index < GROWTHRULE_DIMENSIONS; index++) {
        unsigned __int128 held = hour->waiting.held_ms[index];
        for (uint32_t minute = 0; minute < rule->minutes; minute++) held += hour->minutes[minute].held_ms[index];
        sum.held_ms[index] = cut(held);
    }
    sum.jobs = cut(jobs);
    sum.wait_ms = cut(wait);
    return sum;
}

static growthrule_dimension plain_largest(const growthrule_waits *sum) {
    static const growthrule_dimension words[] = {GROWTHRULE_MEMORY, GROWTHRULE_PROCESSOR, GROWTHRULE_DISK, GROWTHRULE_NETWORK};
    for (uint32_t index = 0; index < GROWTHRULE_DIMENSIONS; index++) {
        bool largest = sum->held_ms[index] != 0;
        for (uint32_t other = 0; other < GROWTHRULE_DIMENSIONS; other++) {
            largest = largest && sum->held_ms[other] <= sum->held_ms[index];
        }
        if (largest) return words[index];
    }
    return GROWTHRULE_NO_DIMENSION;
}

growthrule_now growthrule_kit_plain_now(const growthrule_rule *rule, const growthrule_hour *hour, growthrule_verdict before) {
    growthrule_now now = {0, 0, GROWTHRULE_NO_STATEMENT, GROWTHRULE_NO_DIMENSION, hour->booked_milli};
    unsigned __int128 above_ms = rule->short_ms;
    unsigned __int128 stays_ms = rule->enough_ms;
    growthrule_waits sum = {0};
    bool above = false;
    bool stays = false;
    if (hour->count < rule->minutes) return now;
    sum = plain_sum(rule, hour);
    now.jobs = sum.jobs;
    if (sum.jobs < rule->least_jobs || sum.jobs == 0) return now;
    above = sum.wait_ms > above_ms * sum.jobs;
    stays = before == GROWTHRULE_SHORT && sum.wait_ms >= stays_ms * sum.jobs;
    now.mean_ms = sum.wait_ms / sum.jobs;
    now.verdict = above || stays ? GROWTHRULE_SHORT : GROWTHRULE_ENOUGH;
    if (above || stays) now.dimension = plain_largest(&sum);
    return now;
}

static void plain_day(plain_days *days, const growthrule_hours *hours, uint32_t age) {
    int64_t sum = 0;
    uint32_t seen = 0;
    for (uint32_t back = age * DAY + 1; back <= (age + 1) * DAY; back++) {
        uint32_t figure = hours->booked_milli[hours->count - back];
        if (figure == GROWTHRULE_UNKNOWN) continue;
        sum += figure > GROWTHRULE_BOOKED_MOST_MILLI ? GROWTHRULE_BOOKED_MOST_MILLI : figure;
        seen++;
    }
    days->known += seen;
    if (seen < DAY / 2) return;
    days->values[days->count] = sum * 1000 / seen;
    days->ages[days->count] = age;
    days->count++;
}

static int64_t plain_middle(const int64_t *values, uint32_t count) {
    uint32_t half = (count - 1) / 2;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t smaller = 0;
        uint32_t not_larger = 0;
        for (uint32_t other = 0; other < count; other++) {
            if (values[other] < values[index]) smaller++;
            if (values[other] <= values[index]) not_larger++;
        }
        if (smaller <= half && not_larger > half) return values[index];
    }
    return INT64_MIN;
}

static int64_t plain_slope(const plain_days *days) {
    static int64_t slopes[GROWTHRULE_SLOPES];
    uint32_t count = 0;
    for (uint32_t newer = 0; newer < days->count; newer++) {
        for (uint32_t older = newer + 1; older < days->count; older++) {
            int64_t apart = days->ages[older] - days->ages[newer];
            slopes[count] = (days->values[newer] - days->values[older]) / apart;
            count++;
        }
    }
    return plain_middle(slopes, count);
}

static uint64_t plain_hours(int64_t missing, int64_t slope) {
    uint32_t hours = 0;
    if (missing <= 0) return 0;
    if (slope <= 0) return GROWTHRULE_NEVER;
    while (hours < GROWTHRULE_KIT_MOST_HOURS && (hours + 1) * slope <= missing * DAY) hours++;
    return hours;
}

growthrule_ahead growthrule_kit_plain_ahead(const growthrule_hours *hours) {
    growthrule_ahead ahead = {GROWTHRULE_NEVER, 0, GROWTHRULE_NO_STATEMENT};
    int64_t moved[GROWTHRULE_DAYS] = {0};
    plain_days days = {0};
    int64_t slope = 0;
    int64_t level = 0;
    for (uint32_t age = 0; age < GROWTHRULE_DAYS && age < hours->count / DAY; age++) plain_day(&days, hours, age);
    if (days.known < 48 || days.count < 2) return ahead;
    slope = plain_slope(&days);
    for (uint32_t index = 0; index < days.count; index++) moved[index] = days.values[index] + slope * days.ages[index];
    level = plain_middle(moved, days.count);
    ahead.hours_left = plain_hours((int64_t)hours->full_milli * 1000 - level, slope);
    ahead.level_milli = level < 0 ? 0 : (uint64_t)(level / 1000);
    ahead.verdict = ahead.hours_left <= 167 ? GROWTHRULE_FULL_SOON : GROWTHRULE_ENOUGH;
    return ahead;
}

bool growthrule_kit_same_now(const growthrule_now *mine, const growthrule_now *plain) {
    bool figures = mine->jobs == plain->jobs && mine->mean_ms == plain->mean_ms && mine->booked_milli == plain->booked_milli;
    return figures && mine->verdict == plain->verdict && mine->dimension == plain->dimension;
}

bool growthrule_kit_same_ahead(const growthrule_ahead *mine, const growthrule_ahead *plain) {
    if (mine->verdict != plain->verdict || mine->level_milli != plain->level_milli) return false;
    if (plain->hours_left != GROWTHRULE_KIT_MOST_HOURS) return mine->hours_left == plain->hours_left;
    return mine->hours_left >= GROWTHRULE_KIT_MOST_HOURS && mine->hours_left != GROWTHRULE_NEVER;
}
