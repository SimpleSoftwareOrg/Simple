#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/limits/tests/limits_bench.h"

enum { TABLES = 1008, ACCOUNTS = 6, TABLES_A_DAY = 144, TABLES_AT_WORK = 60, TABLES_A_WINDOW = 30, EVENTS_MOST = 3000 };

static uint32_t work_done(uint32_t table) {
    uint32_t today = table % TABLES_A_DAY;
    return table / TABLES_A_DAY * TABLES_AT_WORK + (today < TABLES_AT_WORK ? today : TABLES_AT_WORK);
}

static uint32_t week_share(uint32_t account, uint32_t table) {
    return work_done(table) * (1000 + 250 * account);
}

static uint32_t hours_share(uint32_t table) {
    uint32_t begin = table - table % TABLES_A_WINDOW;
    return (work_done(table) - work_done(begin)) * 20000;
}

static uint32_t pace_of(uint32_t share, uint32_t before) {
    return share > before ? (share - before) * 6 : 0;
}

static bool see_table(uint32_t table, int64_t week_end_us, bool has_hours) {
    int64_t left = TABLES_A_WINDOW - table % TABLES_A_WINDOW;
    if (!limits_bench_ask()) return false;
    for (uint32_t account = 0; account < ACCOUNTS; account++) {
        uint32_t share = week_share(account, table);
        bench_line line = {.account = BENCH_FIRST + account, .window = "seven_day", .state = "lasts",
                           .reset_us = week_end_us, .used_ppm = share, .age_s = (table * 7 + account) % 15 * BENCH_MINUTE_S,
                           .pace_ppm = pace_of(share, table < 6 ? 0 : week_share(account, table - 6)) / 6};
        bench_line hours = {.account = BENCH_FIRST, .window = "five_hour", .state = "lasts",
                            .reset_us = limits_bench_now() + left * LIMITS_ASK_S * BENCH_SECOND_US,
                            .used_ppm = hours_share(table), .pace_ppm = pace_of(hours_share(table + 1), hours_share(table))};
        if (account == 0 && has_hours) limits_bench_line(&hours);
        limits_bench_line(&line);
    }
    return limits_bench_read();
}

static bool see_week(bool has_hours) {
    int64_t week_end_us;
    if (!limits_bench_open()) return false;
    week_end_us = limits_bench_now() + 7 * BENCH_DAY_S * BENCH_SECOND_US;
    for (uint32_t account = 0; account < ACCOUNTS; account++) {
        if (!limits_bench_add(BENCH_FIRST + account, BENCH_PERSON, CREW_ANTHROPIC)) return false;
    }
    for (uint32_t table = 0; table < TABLES; table++) {
        if (!see_table(table, week_end_us, has_hours)) return false;
    }
    return limits_bench_book()->lost_tables == 0 && limits_bench_total(CREW_KIND_PROC_START_WANTED) == TABLES;
}

static uint32_t samples_and_paces(void) {
    uint32_t seen = limits_bench_total(CREW_KIND_LIMIT_SEEN);
    uint32_t changed = limits_bench_total(CREW_KIND_PACE_CHANGED);
    (void)printf("a week: %u limit_seen, %u pace_changed, %u start_wanted\n", seen, changed, (uint32_t)TABLES);
    return seen + changed;
}

static void t_a_week_of_samples(ctest_t *test) {
    CHECK(test, see_week(false));
    CHECK(test, samples_and_paces() + TABLES < EVENTS_MOST);
    CHECK(test, limits_bench_total(CREW_KIND_LIMIT_SEEN) > ACCOUNTS * TABLES / 6);
    CHECK(test, limits_bench_folds_again());
}

static void t_a_week_with_a_busy_five_hour_limit(ctest_t *test) {
    CHECK(test, see_week(true));
    CHECK(test, samples_and_paces() < EVENTS_MOST);
    CHECK(test, limits_bench_folds_again());
}

CTEST_SUITE("limits_week",
            {"a_week_of_samples", t_a_week_of_samples},
            {"a_week_with_a_busy_five_hour_limit", t_a_week_with_a_busy_five_hour_limit})
