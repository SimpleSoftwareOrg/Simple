#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/growthrule/tests/growthrule_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { SEED = 1224, HOURS = 20000, SERIES = 3000, DAY = 24, ROWS = 4, VERDICTS = 4 };

static simrng_t g_random;
static growthrule_waits g_rows[ROWS];
static growthrule_table g_table;

static uint32_t below(uint32_t most) {
    return simrng_below(&g_random, most) & UINT32_MAX;
}

static growthrule_waits random_row(void) {
    growthrule_waits row = {.jobs = below(21)};
    row.wait_ms = row.jobs * below(130000);
    if (below(20) == 0) row.wait_ms = UINT64_MAX;
    for (uint32_t index = 0; index < GROWTHRULE_DIMENSIONS; index++) row.held_ms[index] = below(4);
    return row;
}

static void t_now_agrees_with_a_plain_computation(ctest_t *test) {
    static const growthrule_verdict words[] = {GROWTHRULE_NO_STATEMENT, GROWTHRULE_ENOUGH, GROWTHRULE_SHORT, GROWTHRULE_FULL_SOON};
    uint32_t seen[VERDICTS] = {0};
    growthrule_rule rule = growthrule_usual();
    rule.minutes = 3;
    simrng_seed(&g_random, SEED);
    for (uint32_t round = 0; round < HOURS; round++) {
        growthrule_hour hour = {.minutes = g_rows, .count = 2 + below(3), .booked_milli = below(1001)};
        growthrule_verdict before = words[below(VERDICTS)];
        growthrule_now now;
        growthrule_now plain;
        for (uint32_t index = 0; index < ROWS; index++) g_rows[index] = random_row();
        hour.waiting = random_row();
        now = growthrule_now_of(&rule, &hour, before);
        plain = growthrule_kit_plain_now(&rule, &hour, before);
        CHECK(test, growthrule_kit_same_now(&now, &plain));
        seen[now.verdict]++;
    }
    CHECK(test, seen[GROWTHRULE_NO_STATEMENT] >= 1000);
    CHECK(test, seen[GROWTHRULE_ENOUGH] >= 1000);
    CHECK(test, seen[GROWTHRULE_SHORT] >= 1000);
}

static void random_day(uint32_t *figures, uint32_t level) {
    bool wild = below(8) == 0;
    bool half = below(4) == 0;
    for (uint32_t index = 0; index < DAY; index++) {
        uint32_t noise = below(5);
        figures[index] = wild ? below(3000) : level + noise;
        if (half && below(2) == 0) figures[index] = GROWTHRULE_UNKNOWN;
    }
}

static growthrule_hours random_hours(void) {
    uint32_t days = below(17);
    uint32_t base = below(1000);
    uint32_t growth = below(60);
    uint32_t away = days == 0 ? 0 : below(DAY);
    for (uint32_t day = 0; day < days; day++) random_day(growthrule_kit_figures() + (size_t)day * DAY, base + growth * day);
    return (growthrule_hours){growthrule_kit_figures() + away, days * DAY - away, 1000};
}

static void t_ahead_agrees_with_a_plain_computation(ctest_t *test) {
    uint32_t seen[VERDICTS] = {0};
    simrng_seed(&g_random, SEED);
    for (uint32_t round = 0; round < SERIES; round++) {
        growthrule_hours hours = random_hours();
        growthrule_ahead ahead = growthrule_ahead_of(&g_table, &hours);
        growthrule_ahead plain = growthrule_kit_plain_ahead(&hours);
        CHECK(test, growthrule_kit_same_ahead(&ahead, &plain));
        seen[ahead.verdict]++;
    }
    CHECK(test, seen[GROWTHRULE_NO_STATEMENT] >= 300);
    CHECK(test, seen[GROWTHRULE_ENOUGH] >= 300);
    CHECK(test, seen[GROWTHRULE_FULL_SOON] >= 300);
}

CTEST_SUITE("growthrule_random",
            {"now_agrees_with_a_plain_computation", t_now_agrees_with_a_plain_computation},
            {"ahead_agrees_with_a_plain_computation", t_ahead_agrees_with_a_plain_computation})
