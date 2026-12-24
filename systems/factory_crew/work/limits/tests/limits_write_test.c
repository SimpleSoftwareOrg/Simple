#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/limits/tests/limits_bench.h"

enum { HALF_USED = 500000, SLOW_PACE = 1000, FIRST_MANY = 1000 };

static bench_line week_line(void) {
    return (bench_line){.account = BENCH_FIRST, .window = "seven_day", .state = "lasts", .used_ppm = HALF_USED,
                        .pace_ppm = SLOW_PACE, .reset_us = limits_bench_now() + 3 * BENCH_DAY_S * BENCH_SECOND_US};
}

static bool open_with(bench_line *line) {
    if (!limits_bench_open() || !limits_bench_add(BENCH_FIRST, BENCH_PERSON, CREW_ANTHROPIC)) return false;
    *line = week_line();
    return limits_bench_see(line) && limits_bench_count(CREW_KIND_LIMIT_SEEN) == 1;
}

static void t_a_point_is_written_and_half_a_point_is_not(ctest_t *test) {
    static const struct {
        int32_t moved;
        uint32_t written;
    } cases[] = {{5000, 0}, {9999, 0}, {10000, 1}, {-5000, 0}, {-9999, 0}, {-10000, 1}, {0, 0}};
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        bench_line line;
        CHECK(test, open_with(&line));
        line.used_ppm = (uint32_t)(HALF_USED + cases[index].moved);
        CHECK(test, limits_bench_see(&line));
        CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_LIMIT_SEEN), cases[index].written);
    }
}

static void t_two_halves_of_a_point_are_one(ctest_t *test) {
    bench_line line;
    CHECK(test, open_with(&line));
    line.used_ppm += BENCH_POINT / 2;
    CHECK(test, limits_bench_see(&line));
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_LIMIT_SEEN), 0);
    line.used_ppm += BENCH_POINT / 2;
    CHECK(test, limits_bench_see(&line));
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_LIMIT_SEEN), 1);
}

static void t_another_state_or_reset_is_written(ctest_t *test) {
    static const struct {
        const char *state;
        int64_t moved_s;
        uint32_t written;
    } cases[] = {{"lasts", 59, 0}, {"lasts", 60, 1}, {"lasts", -59, 0}, {"lasts", -60, 1}, {"may-empty", 0, 1}};
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        bench_line line;
        CHECK(test, open_with(&line));
        line.state = cases[index].state;
        line.reset_us += cases[index].moved_s * BENCH_SECOND_US;
        CHECK(test, limits_bench_see(&line));
        CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_LIMIT_SEEN), cases[index].written);
    }
}

static void t_a_reset_that_is_lost_is_written(ctest_t *test) {
    bench_line line;
    CHECK(test, open_with(&line));
    line.reset_us = 0;
    CHECK(test, limits_bench_see(&line));
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_LIMIT_SEEN), 1);
    CHECK_EQ_U64(test, limits_bench_pace(BENCH_FIRST, CREW_WINDOW_WEEK, 0), CREW_PACE_NOT_KNOWN);
}

static void t_a_share_that_is_lost_is_written(ctest_t *test) {
    bench_line line;
    CHECK(test, open_with(&line));
    line.used_ppm = 0;
    CHECK(test, limits_bench_see(&line));
    line.has_no_share = true;
    CHECK(test, limits_bench_see(&line));
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_LIMIT_SEEN), 1);
    CHECK_EQ_U64(test, limits_bench_pace(BENCH_FIRST, CREW_WINDOW_WEEK, 0), CREW_PACE_NOT_KNOWN);
}

static void t_each_column_goes_to_its_field(ctest_t *test) {
    static const char text[] = "501\tseven_day\t270000\t1700000500123\t1\t4500\t1700000300000\t1700000400000\tmay-empty\t1699999990000\nend\t1\n";
    const limits_row *row;
    crew_limit_seen seen = {.account = 501, .read_us = 1699999990000000, .resets_us = 1700000500123000,
                            .early_end_us = 1700000300000000, .late_end_us = 1700000400000000, .used_ppm = 270000,
                            .pace_ppm_per_hour = 4500, .known = 31, .window = CREW_WINDOW_WEEK,
                            .state = CREW_LIMIT_MAY_EMPTY, .source = CREW_FROM_USAGE};
    CHECK(test, limits_bench_open() && limits_bench_add(501, BENCH_PERSON, CREW_ANTHROPIC) && limits_bench_ask());
    limits_bench_text(text, sizeof text - 1);
    CHECK(test, limits_bench_store(limits_bench_book()->run.number, PROC_STREAM_STDOUT));
    row = limits_bench_row(501, CREW_WINDOW_WEEK, 0);
    CHECK(test, row != NULL);
    if (row != NULL) CHECK_EQ_MEM(test, &row->seen, sizeof row->seen, &seen, sizeof seen);
}

static void t_a_quiet_limit_is_written_before_an_hour_is_over(ctest_t *test) {
    bench_line line;
    CHECK(test, open_with(&line));
    for (uint32_t table = 1; table <= 10; table++) {
        CHECK(test, limits_bench_see(&line));
        CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_LIMIT_SEEN), table % 5 == 0 ? 1 : 0);
        CHECK(test, limits_bench_pace(BENCH_FIRST, CREW_WINDOW_WEEK, 0) != CREW_PACE_NOT_KNOWN);
    }
}

static void t_an_older_sample_changes_nothing(ctest_t *test) {
    bench_line line;
    CHECK(test, open_with(&line));
    line.used_ppm = 0;
    line.age_s = 11 * BENCH_MINUTE_S;
    CHECK(test, limits_bench_see(&line));
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_LIMIT_SEEN), 0);
    CHECK_EQ_U64(test, limits_bench_row(BENCH_FIRST, CREW_WINDOW_WEEK, 0)->seen.used_ppm, HALF_USED);
}

static void t_a_sample_from_the_future_changes_nothing(ctest_t *test) {
    bench_line line;
    CHECK(test, open_with(&line));
    line.used_ppm = 0;
    line.age_s = -1;
    CHECK(test, limits_bench_see(&line));
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_LIMIT_SEEN), 0);
}

static void t_two_weekly_limits_of_one_account_stay_two(ctest_t *test) {
    bench_line line;
    const limits_row *whole;
    const limits_row *other;
    CHECK(test, open_with(&line));
    CHECK(test, limits_bench_ask());
    limits_bench_line(&line);
    line.window = "seven_day_overage_included";
    line.used_ppm = 990000;
    limits_bench_line(&line);
    CHECK(test, limits_bench_read());
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_LIMIT_SEEN), 1);
    whole = limits_bench_row(BENCH_FIRST, CREW_WINDOW_WEEK, CREW_LIMIT_WHOLE_ACCOUNT);
    other = limits_bench_row(BENCH_FIRST, CREW_WINDOW_WEEK, CREW_LIMIT_ANTHROPIC_OVERAGE);
    CHECK(test, whole != NULL && whole->seen.used_ppm == HALF_USED);
    CHECK(test, other != NULL && other->seen.used_ppm == 990000);
}

static void t_a_name_without_a_number_is_not_written_and_not_fine(ctest_t *test) {
    static const char *const strange[] = {"seven_day_new", "seven_da", "gemini-weekly"};
    for (uint32_t index = 0; index < sizeof strange / sizeof strange[0]; index++) {
        bench_line line;
        CHECK(test, limits_bench_open() && limits_bench_add(BENCH_FIRST, BENCH_PERSON, CREW_ANTHROPIC));
        line = week_line();
        line.window = strange[index];
        CHECK(test, limits_bench_see(&line));
        CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_LIMIT_SEEN), 0);
        CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_PACE_CHANGED), 0);
        for (uint8_t group = 0; group <= CREW_LIMIT_GROUP_MOST; group++) {
            CHECK_EQ_U64(test, limits_bench_pace(BENCH_FIRST, CREW_WINDOW_WEEK, group), CREW_PACE_NOT_KNOWN);
        }
    }
}

static void t_each_name_has_its_number(ctest_t *test) {
    static const struct {
        const char *text;
        uint8_t vendor;
        uint8_t window;
        uint8_t group;
    } cases[] = {{"five_hour", CREW_ANTHROPIC, CREW_WINDOW_HOURS, 0},
                 {"seven_day", CREW_ANTHROPIC, CREW_WINDOW_WEEK, 0},
                 {"seven_day_overage_included", CREW_ANTHROPIC, CREW_WINDOW_WEEK, 1},
                 {"gemini-5h", CREW_GOOGLE, CREW_WINDOW_HOURS, 1},
                 {"gemini-weekly", CREW_GOOGLE, CREW_WINDOW_WEEK, 1},
                 {"3p-5h", CREW_GOOGLE, CREW_WINDOW_HOURS, 2},
                 {"3p-weekly", CREW_GOOGLE, CREW_WINDOW_WEEK, 2}};
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        bench_line line;
        CHECK(test, limits_bench_open() && limits_bench_add(BENCH_FIRST, BENCH_PERSON, cases[index].vendor));
        line = week_line();
        line.window = cases[index].text;
        CHECK(test, limits_bench_see(&line));
        CHECK(test, limits_bench_row(BENCH_FIRST, cases[index].window, cases[index].group) != NULL);
    }
}

static void t_a_stranger_and_a_closed_account_are_left_out(ctest_t *test) {
    bench_line line;
    CHECK(test, open_with(&line));
    CHECK(test, limits_bench_change(BENCH_FIRST, CREW_CHANGED_CLOSED, 0, 0));
    CHECK(test, limits_bench_see(&line));
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_LIMIT_SEEN), 0);
    line.account = BENCH_SECOND;
    CHECK(test, limits_bench_see(&line));
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_LIMIT_SEEN), 0);
}

static bool see_many(const bench_line *line) {
    bench_line next = *line;
    if (!limits_bench_ask()) return false;
    for (uint32_t index = 0; index < LIMITS_ACCOUNTS; index++) {
        next.account = FIRST_MANY + index;
        next.window = "five_hour";
        limits_bench_line(&next);
        next.window = "seven_day";
        limits_bench_line(&next);
    }
    return limits_bench_read();
}

static void t_what_is_too_much_for_one_table_comes_with_the_next(ctest_t *test) {
    bench_line line;
    CHECK(test, limits_bench_open());
    line = week_line();
    for (uint32_t index = 0; index < LIMITS_ACCOUNTS; index++) {
        CHECK(test, limits_bench_add(FIRST_MANY + index, BENCH_PERSON, CREW_ANTHROPIC));
    }
    CHECK(test, see_many(&line));
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_LIMIT_SEEN), LIMITS_SENT_MOST);
    line.used_ppm += 5 * BENCH_POINT;
    CHECK(test, see_many(&line));
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_LIMIT_SEEN), LIMITS_SENT_MOST);
    CHECK(test, limits_bench_row(FIRST_MANY + LIMITS_ACCOUNTS - 1, CREW_WINDOW_WEEK, 0) != NULL);
    CHECK(test, limits_bench_folds_again());
}

CTEST_SUITE("limits_write",
            {"a_point_is_written_and_half_a_point_is_not", t_a_point_is_written_and_half_a_point_is_not},
            {"two_halves_of_a_point_are_one", t_two_halves_of_a_point_are_one},
            {"another_state_or_reset_is_written", t_another_state_or_reset_is_written},
            {"a_reset_that_is_lost_is_written", t_a_reset_that_is_lost_is_written},
            {"a_share_that_is_lost_is_written", t_a_share_that_is_lost_is_written},
            {"each_column_goes_to_its_field", t_each_column_goes_to_its_field},
            {"a_quiet_limit_is_written_before_an_hour_is_over", t_a_quiet_limit_is_written_before_an_hour_is_over},
            {"an_older_sample_changes_nothing", t_an_older_sample_changes_nothing},
            {"a_sample_from_the_future_changes_nothing", t_a_sample_from_the_future_changes_nothing},
            {"two_weekly_limits_of_one_account_stay_two", t_two_weekly_limits_of_one_account_stay_two},
            {"a_name_without_a_number_is_not_written_and_not_fine",
             t_a_name_without_a_number_is_not_written_and_not_fine},
            {"each_name_has_its_number", t_each_name_has_its_number},
            {"a_stranger_and_a_closed_account_are_left_out", t_a_stranger_and_a_closed_account_are_left_out},
            {"what_is_too_much_for_one_table_comes_with_the_next",
             t_what_is_too_much_for_one_table_comes_with_the_next})
