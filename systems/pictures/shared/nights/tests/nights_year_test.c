#include <string.h>

#include "ctest/ctest.h"
#include "systems/pictures/shared/nights/tests/nights_bench.h"

enum { YEAR_NIGHTS = 312, YEAR_FIRST_DAY = 20819, YEAR_DAYS = 365, YEAR_AHEAD_DAYS = 40, YEAR_TODAY = YEAR_FIRST_DAY + 330 };

enum { YEAR_PARTS = 3, YEAR_STEPS = YEAR_NIGHTS * YEAR_PARTS, YEAR_SEEDS = 6 };

static uint32_t year_random;
static uint16_t year_order[YEAR_STEPS];
static nights_state year_kept;

static int64_t year_end_day(uint32_t night) {
    return YEAR_FIRST_DAY + (int64_t)(night - 1) * YEAR_DAYS / YEAR_NIGHTS + 1;
}

static uint32_t year_pick(uint32_t count) {
    year_random = year_random * 1664525u + 1013904223u;
    return (year_random >> 8) % count;
}

static void year_fact(uint32_t night, uint32_t part) {
    char text[16] = "Night 000";
    text[6] = (char)('0' + night / 100 % 10);
    text[7] = (char)('0' + night / 10 % 10);
    text[8] = (char)('0' + night % 10);
    nights_bench_day(year_end_day(night) - YEAR_AHEAD_DAYS);
    if (part == 0) nights_bench_event(night, year_end_day(night));
    if (part == 1) nights_bench_name(night, text);
    if (part == 2) nights_bench_lineup(night, text, 9);
}

static bool year_held(uint32_t night, bool whole) {
    const nights_night *held = nights_bench_night(night);
    if (held == NULL || held->end_s != year_end_day(night) * NIGHTS_BENCH_DAY_S) return false;
    return !whole || (held->name_bytes == 9 && held->djs_bytes == 9);
}

static uint32_t year_lost(int64_t today, int64_t ahead, bool whole) {
    uint32_t lost = 0;
    for (uint32_t night = 1; night <= YEAR_NIGHTS; night++) {
        if (year_end_day(night) <= today || year_end_day(night) > today + ahead) continue;
        lost += year_held(night, whole) ? 0u : 1u;
    }
    return lost;
}

static void year_enter(int64_t day) {
    for (uint32_t night = 1; night <= YEAR_NIGHTS; night++) {
        int64_t entered = year_end_day(night) - YEAR_AHEAD_DAYS;
        if (entered != day && !(day == YEAR_FIRST_DAY && entered < day)) continue;
        for (uint32_t part = 0; part < YEAR_PARTS; part++) year_fact(night, part);
    }
}

static uint32_t year_in_history_order(bool ticks) {
    uint32_t lost = 0;
    nights_bench_open();
    for (int64_t day = YEAR_FIRST_DAY; day < YEAR_FIRST_DAY + YEAR_DAYS; day++) {
        if (ticks) nights_bench_tick(day);
        year_enter(day);
        lost += year_lost(day, YEAR_AHEAD_DAYS, true);
    }
    return lost;
}

static void t_a_year_in_history_order_never_loses_an_upcoming_night(ctest_t *test) {
    CHECK_EQ_U64(test, year_in_history_order(true), 0);
    CHECK_EQ_U64(test, nights_bench_book()->not_held, 0);
    memcpy(&year_kept, nights_bench_state(), sizeof year_kept);
    CHECK_EQ_U64(test, year_in_history_order(true), 0);
    CHECK(test, memcmp(&year_kept, nights_bench_state(), sizeof year_kept) == 0);
    CHECK_EQ_U64(test, year_in_history_order(false), 0);
}

static void year_shuffle(uint32_t steps, uint32_t group) {
    for (uint32_t index = 0; index < steps; index++) year_order[index] = index & UINT16_MAX;
    for (uint32_t last = steps / group - 1; last > 0; last--) {
        uint32_t other = year_pick(last + 1);
        for (uint32_t part = 0; part < group; part++) {
            uint16_t kept = year_order[last * group + part];
            year_order[last * group + part] = year_order[other * group + part];
            year_order[other * group + part] = kept;
        }
    }
}

static void year_shuffle_parts(void) {
    for (uint32_t night = 0; night < YEAR_NIGHTS; night++) {
        uint16_t *parts = &year_order[night * YEAR_PARTS];
        for (uint32_t last = YEAR_PARTS - 1; last > 0; last--) {
            uint32_t other = year_pick(last + 1);
            uint16_t kept = parts[last];
            parts[last] = parts[other];
            parts[other] = kept;
        }
    }
}

static void year_run(uint32_t seed, bool together, bool tick) {
    year_random = seed;
    year_shuffle(YEAR_STEPS, together ? YEAR_PARTS : 1);
    if (together) year_shuffle_parts();
    nights_bench_open();
    if (tick) nights_bench_tick(YEAR_TODAY);
    for (uint32_t index = 0; index < YEAR_STEPS; index++) {
        year_fact(year_order[index] / YEAR_PARTS + 1u, year_order[index] % YEAR_PARTS);
    }
}

static void year_check(ctest_t *test, uint32_t seed, bool together, bool tick) {
    year_run(seed, together, tick);
    CHECK_EQ_U64(test, year_lost(YEAR_TODAY, YEAR_DAYS, together), 0);
    memcpy(&year_kept, nights_bench_state(), sizeof year_kept);
    year_run(seed, together, tick);
    CHECK(test, memcmp(&year_kept, nights_bench_state(), sizeof year_kept) == 0);
}

static void t_random_order_of_nights_keeps_every_upcoming_night_whole(ctest_t *test) {
    for (uint32_t seed = 1; seed <= YEAR_SEEDS; seed++) {
        year_check(test, seed, true, true);
        year_check(test, seed, true, false);
    }
}

static void t_random_order_of_facts_keeps_every_upcoming_night(ctest_t *test) {
    for (uint32_t seed = 1; seed <= YEAR_SEEDS; seed++) {
        year_check(test, seed, false, true);
        year_check(test, seed, false, false);
    }
}

CTEST_SUITE("nights_year",
            {"a_year_in_history_order_never_loses_an_upcoming_night", t_a_year_in_history_order_never_loses_an_upcoming_night},
            {"random_order_of_nights_keeps_every_upcoming_night_whole", t_random_order_of_nights_keeps_every_upcoming_night_whole},
            {"random_order_of_facts_keeps_every_upcoming_night", t_random_order_of_facts_keeps_every_upcoming_night})
