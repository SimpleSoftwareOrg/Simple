#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/limits/tests/limits_bench.h"

enum { USED = 400000, HOURS_LEFT = 100, FAST_PACE = 8000, FITTING_PACE = 6000, CRAWL_PACE = 1000, TABLES_IN_HOUR = 6 };

static bool open_with(bench_line *line, uint32_t pace_ppm) {
    if (!limits_bench_open() || !limits_bench_add(BENCH_FIRST, BENCH_PERSON, CREW_ANTHROPIC)) return false;
    *line = (bench_line){.account = BENCH_FIRST, .window = "seven_day", .state = "lasts", .used_ppm = USED,
                         .pace_ppm = pace_ppm,
                         .reset_us = limits_bench_now() + HOURS_LEFT * BENCH_HOUR_S * BENCH_SECOND_US};
    return true;
}

static uint8_t pace_now(void) {
    return limits_bench_pace(BENCH_FIRST, CREW_WINDOW_WEEK, 0);
}

static bool said(uint8_t pace, crew_pace_changed *changed) {
    if (limits_bench_count(CREW_KIND_PACE_CHANGED) != 1) return false;
    return limits_bench_output(CREW_KIND_PACE_CHANGED, 0, changed, sizeof *changed) && changed->state == pace;
}

static bool see_tables(const bench_line *line, uint32_t count) {
    for (uint32_t table = 0; table < count; table++) {
        if (!limits_bench_see(line)) return false;
    }
    return true;
}

static void t_the_pace_is_reported_once_and_taken_back(ctest_t *test) {
    bench_line line;
    crew_pace_changed changed = {0};
    int64_t first_us;
    CHECK(test, open_with(&line, FAST_PACE) && limits_bench_see(&line));
    first_us = limits_bench_now();
    CHECK(test, said(CREW_PACE_FITS, &changed));
    CHECK(test, see_tables(&line, 3 * TABLES_IN_HOUR));
    CHECK_EQ_U64(test, pace_now(), CREW_PACE_FAST);
    CHECK_EQ_U64(test, limits_bench_total(CREW_KIND_PACE_CHANGED), 2);
    CHECK_EQ_I64(test, limits_bench_row(BENCH_FIRST, CREW_WINDOW_WEEK, 0)->since_us, first_us);
    line.pace_ppm = FITTING_PACE;
    CHECK(test, see_tables(&line, TABLES_IN_HOUR));
    CHECK_EQ_U64(test, pace_now(), CREW_PACE_FITS);
    CHECK_EQ_U64(test, limits_bench_total(CREW_KIND_PACE_CHANGED), 3);
    CHECK(test, limits_bench_folds_again());
}

static void t_the_report_holds_owner_forecast_and_goal(ctest_t *test) {
    bench_line line;
    crew_pace_changed changed = {0};
    CHECK(test, open_with(&line, CRAWL_PACE));
    CHECK(test, limits_bench_change(BENCH_FIRST, CREW_CHANGED_GOAL, 900, 0));
    CHECK(test, limits_bench_see(&line) && said(CREW_PACE_FITS, &changed));
    CHECK_EQ_U64(test, changed.account, BENCH_FIRST);
    CHECK_EQ_U64(test, changed.owner, BENCH_PERSON);
    CHECK_EQ_U64(test, changed.goal_ppm, 900000);
    CHECK_EQ_U64(test, changed.forecast_ppm, 500000);
    CHECK_EQ_I64(test, changed.resets_us, line.reset_us);
    CHECK_EQ_I64(test, changed.since_us, limits_bench_now());
    CHECK_EQ_U64(test, changed.window, CREW_WINDOW_WEEK);
}

static int64_t far_since(void) {
    return limits_bench_row(BENCH_FIRST, CREW_WINDOW_WEEK, 0)->line.since_us;
}

static bool open_fast(bench_line *line, uint32_t tables, int64_t age_s) {
    if (!open_with(line, FAST_PACE)) return false;
    line->age_s = age_s;
    return see_tables(line, tables) && pace_now() == CREW_PACE_FAST;
}

static bool lose_table(const bench_line *line) {
    if (!limits_bench_ask() || !limits_bench_ask() || pace_now() != CREW_PACE_FAST) return false;
    limits_bench_line(line);
    return limits_bench_read() && limits_bench_book()->lost_tables == 1;
}

static bool survives_a_lost_table(uint32_t tables, int64_t age_s) {
    bench_line line;
    int64_t since_us;
    if (!open_fast(&line, tables, age_s)) return false;
    since_us = far_since();
    if (!lose_table(&line) || !see_tables(&line, TABLES_IN_HOUR)) return false;
    return far_since() == since_us && limits_bench_total(CREW_KIND_PACE_CHANGED) == 2;
}

static void t_one_lost_table_changes_no_pace(ctest_t *test) {
    for (uint32_t tables = 10; tables < 10 + 2 * TABLES_IN_HOUR; tables++) {
        for (int64_t minutes = 0; minutes < 20; minutes++) CHECK(test, survives_a_lost_table(tables, minutes * BENCH_MINUTE_S));
    }
}

static void t_an_old_sample_is_unknown(ctest_t *test) {
    bench_line line;
    crew_pace_changed changed = {0};
    CHECK(test, open_with(&line, FITTING_PACE) && limits_bench_see(&line));
    limits_bench_pass(BENCH_HOUR_S);
    CHECK_EQ_U64(test, pace_now(), CREW_PACE_FITS);
    CHECK(test, limits_bench_tick());
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_PACE_CHANGED), 0);
    limits_bench_pass(1);
    CHECK_EQ_U64(test, pace_now(), CREW_PACE_NOT_KNOWN);
    limits_bench_pass(LIMITS_ASK_S);
    CHECK(test, limits_bench_tick() && said(CREW_PACE_NOT_KNOWN, &changed));
    CHECK_EQ_U64(test, changed.forecast_ppm, UINT32_MAX);
}

static void t_a_table_with_the_same_old_sample_does_not_make_it_young(ctest_t *test) {
    bench_line line;
    CHECK(test, open_with(&line, FITTING_PACE));
    for (uint32_t table = 0; table <= TABLES_IN_HOUR; table++) {
        CHECK(test, limits_bench_see(&line));
        CHECK_EQ_U64(test, pace_now(), CREW_PACE_FITS);
        line.age_s += LIMITS_ASK_S;
    }
    CHECK(test, limits_bench_see(&line));
    CHECK_EQ_U64(test, pace_now(), CREW_PACE_NOT_KNOWN);
    CHECK_EQ_U64(test, limits_bench_total(CREW_KIND_PACE_CHANGED), 2);
}

static void t_a_stale_share_is_unknown(ctest_t *test) {
    bench_line line;
    CHECK(test, open_with(&line, FITTING_PACE) && limits_bench_see(&line));
    line.state = "stale";
    CHECK(test, limits_bench_see(&line));
    CHECK_EQ_U64(test, pace_now(), CREW_PACE_NOT_KNOWN);
}

static void t_who_stopped_an_account_is_not_told_that_it_is_slow(ctest_t *test) {
    bench_line line;
    int64_t until_us;
    CHECK(test, open_with(&line, CRAWL_PACE));
    until_us = limits_bench_now() + 5 * BENCH_HOUR_S * BENCH_SECOND_US;
    CHECK(test, limits_bench_change(BENCH_FIRST, CREW_CHANGED_WORD, CREW_WORD_STOP, until_us));
    CHECK(test, see_tables(&line, 3 * TABLES_IN_HOUR));
    CHECK_EQ_U64(test, limits_bench_total(CREW_KIND_PACE_CHANGED), 1);
    CHECK(test, see_tables(&line, 3 * TABLES_IN_HOUR));
    CHECK_EQ_U64(test, pace_now(), CREW_PACE_SLOW);
    CHECK_EQ_U64(test, limits_bench_total(CREW_KIND_PACE_CHANGED), 2);
}

static void t_another_goal_changes_the_pace(ctest_t *test) {
    bench_line line;
    CHECK(test, open_with(&line, FITTING_PACE) && see_tables(&line, 2 * TABLES_IN_HOUR));
    CHECK_EQ_U64(test, pace_now(), CREW_PACE_FITS);
    CHECK(test, limits_bench_change(BENCH_FIRST, CREW_CHANGED_GOAL, 800, 0));
    CHECK(test, see_tables(&line, 2 * TABLES_IN_HOUR));
    CHECK_EQ_U64(test, pace_now(), CREW_PACE_FAST);
}

static void t_an_empty_limit_below_its_goal_was_too_fast(ctest_t *test) {
    bench_line line;
    CHECK(test, open_with(&line, 0));
    CHECK(test, limits_bench_change(BENCH_FIRST, CREW_CHANGED_GOAL, 800, 0));
    line.state = "empty";
    line.has_no_pace = true;
    line.used_ppm = PACELINE_WHOLE_PPM;
    CHECK(test, see_tables(&line, 2 * TABLES_IN_HOUR));
    CHECK_EQ_U64(test, pace_now(), CREW_PACE_FAST);
}

static void t_a_clock_that_was_set_back_blocks_nothing(ctest_t *test) {
    bench_line line;
    CHECK(test, open_with(&line, FITTING_PACE) && limits_bench_see(&line));
    limits_bench_pass(-BENCH_DAY_S);
    CHECK_EQ_U64(test, limits_need(limits_bench_book(), limits_bench_now()).seconds, 1);
    line.reset_us -= BENCH_DAY_S * BENCH_SECOND_US;
    CHECK(test, limits_bench_see(&line));
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_LIMIT_SEEN), 1);
    CHECK_EQ_U64(test, pace_now(), CREW_PACE_FITS);
}

CTEST_SUITE("limits_pace",
            {"the_pace_is_reported_once_and_taken_back", t_the_pace_is_reported_once_and_taken_back},
            {"the_report_holds_owner_forecast_and_goal", t_the_report_holds_owner_forecast_and_goal},
            {"one_lost_table_changes_no_pace", t_one_lost_table_changes_no_pace},
            {"an_old_sample_is_unknown", t_an_old_sample_is_unknown},
            {"a_table_with_the_same_old_sample_does_not_make_it_young",
             t_a_table_with_the_same_old_sample_does_not_make_it_young},
            {"a_stale_share_is_unknown", t_a_stale_share_is_unknown},
            {"who_stopped_an_account_is_not_told_that_it_is_slow",
             t_who_stopped_an_account_is_not_told_that_it_is_slow},
            {"another_goal_changes_the_pace", t_another_goal_changes_the_pace},
            {"an_empty_limit_below_its_goal_was_too_fast", t_an_empty_limit_below_its_goal_was_too_fast},
            {"a_clock_that_was_set_back_blocks_nothing", t_a_clock_that_was_set_back_blocks_nothing})
