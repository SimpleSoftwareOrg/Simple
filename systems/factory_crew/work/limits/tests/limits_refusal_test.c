#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/limits/tests/limits_bench.h"

enum { WEEK_USED = 600000, HOURS_USED = 900000, PACE = 1000, HOURS_LEFT_S = 2 * BENCH_HOUR_S, WEEK_LEFT_S = 3 * BENCH_DAY_S };

static int64_t in_seconds(int64_t seconds) {
    return limits_bench_now() + seconds * BENCH_SECOND_US;
}

static bool see_both(int64_t hours_us, int64_t week_us, uint32_t hours_used_ppm) {
    bench_line line = {.account = BENCH_FIRST, .window = "five_hour", .state = "lasts", .reset_us = hours_us,
                       .used_ppm = hours_used_ppm, .pace_ppm = PACE};
    if (!limits_bench_ask()) return false;
    limits_bench_line(&line);
    line.window = "seven_day";
    line.reset_us = week_us;
    line.used_ppm = WEEK_USED;
    limits_bench_line(&line);
    return limits_bench_read();
}

static bool open_with(uint8_t vendor) {
    return limits_bench_open() && limits_bench_add(BENCH_FIRST, BENCH_PERSON, vendor);
}

static bool is_refused(uint8_t window) {
    const limits_row *row = limits_bench_row(BENCH_FIRST, window, 0);
    return row != NULL && limits_refusal(row).answered && row->seen.state == CREW_LIMIT_EMPTY &&
           row->seen.source == CREW_FROM_REFUSAL;
}

static void t_a_refusal_goes_to_the_limit_with_its_reset(ctest_t *test) {
    static const struct {
        int64_t reset_s;
        uint8_t window;
        uint8_t other;
    } cases[] = {{HOURS_LEFT_S + 3500, CREW_WINDOW_HOURS, CREW_WINDOW_WEEK},
                 {WEEK_LEFT_S - 3500, CREW_WINDOW_WEEK, CREW_WINDOW_HOURS},
                 {4 * BENCH_HOUR_S, CREW_WINDOW_HOURS, CREW_WINDOW_WEEK},
                 {6 * BENCH_DAY_S, CREW_WINDOW_WEEK, CREW_WINDOW_HOURS}};
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK(test, open_with(CREW_ANTHROPIC));
        CHECK(test, see_both(in_seconds(HOURS_LEFT_S), in_seconds(WEEK_LEFT_S), HOURS_USED));
        CHECK(test, limits_bench_refuse(BENCH_FIRST, in_seconds(cases[index].reset_s)));
        CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_LIMIT_SEEN), 1);
        CHECK(test, is_refused(cases[index].window) && !is_refused(cases[index].other));
        CHECK_EQ_I64(test, limits_bench_row(BENCH_FIRST, cases[index].window, 0)->refused_until_us,
                     in_seconds(cases[index].reset_s));
    }
}

static void t_a_week_that_ends_soon_is_not_taken_for_the_short_limit(ctest_t *test) {
    CHECK(test, open_with(CREW_ANTHROPIC));
    CHECK(test, see_both(in_seconds(4 * BENCH_HOUR_S), in_seconds(HOURS_LEFT_S), HOURS_USED));
    CHECK(test, limits_bench_refuse(BENCH_FIRST, in_seconds(HOURS_LEFT_S + BENCH_MINUTE_S)));
    CHECK(test, is_refused(CREW_WINDOW_WEEK) && !is_refused(CREW_WINDOW_HOURS));
}

static bool open_and_see(uint32_t hours_used_ppm) {
    return open_with(CREW_ANTHROPIC) && see_both(in_seconds(HOURS_LEFT_S), in_seconds(WEEK_LEFT_S), hours_used_ppm);
}

static void t_a_refusal_without_a_reset_goes_to_the_fullest_limit(ctest_t *test) {
    CHECK(test, open_and_see(HOURS_USED));
    CHECK(test, limits_bench_refuse(BENCH_FIRST, 0));
    CHECK(test, is_refused(CREW_WINDOW_HOURS) && !is_refused(CREW_WINDOW_WEEK));
    CHECK(test, !limits_refusal(limits_bench_row(BENCH_FIRST, CREW_WINDOW_HOURS, 0)).reset_known);
    CHECK(test, open_and_see(WEEK_USED / 2));
    CHECK(test, limits_bench_refuse(BENCH_FIRST, limits_bench_now() - 1));
    CHECK(test, is_refused(CREW_WINDOW_WEEK) && !is_refused(CREW_WINDOW_HOURS));
}

static void t_r14_a_refusal_closes_until_the_reset(ctest_t *test) {
    int64_t reset_us;
    paceline_rule rule;
    paceline_reading reading;
    paceline_question question = {.word = PACELINE_NO_WORD};
    const limits_account *account;
    CHECK(test, open_with(CREW_ANTHROPIC));
    reset_us = in_seconds(HOURS_LEFT_S);
    CHECK(test, limits_bench_refuse(BENCH_FIRST, reset_us) && is_refused(CREW_WINDOW_HOURS));
    CHECK(test, see_both(reset_us, in_seconds(WEEK_LEFT_S), WEEK_USED));
    account = limits_find(limits_bench_book(), BENCH_FIRST);
    CHECK_EQ_U64(test, account->rows[0].seen.used_ppm, WEEK_USED);
    CHECK_EQ_U64(test, account->rows[0].seen.source, CREW_FROM_USAGE);
    CHECK(test, limits_is_empty(account, limits_bench_now()));
    rule = limits_rule(account);
    reading = limits_reading(&account->rows[0]);
    question.limit = limits_refusal(&account->rows[0]);
    CHECK_EQ_U64(test, paceline_may_start(&rule, &reading, &question, limits_bench_now()).start, PACELINE_START_LIMITED);
    CHECK(test, limits_is_empty(account, reset_us - 1) && !limits_is_empty(account, reset_us));
}

static void t_the_same_refusal_of_many_runs_is_written_once(ctest_t *test) {
    int64_t reset_us;
    CHECK(test, open_with(CREW_ANTHROPIC));
    reset_us = in_seconds(HOURS_LEFT_S);
    for (uint32_t run = 0; run < 5; run++) {
        CHECK(test, limits_bench_refuse(BENCH_FIRST, reset_us));
        limits_bench_pass(BENCH_MINUTE_S);
    }
    CHECK_EQ_U64(test, limits_bench_total(CREW_KIND_LIMIT_SEEN), 1);
}

static void t_an_older_table_does_not_lift_a_refusal(ctest_t *test) {
    bench_line line = {.account = BENCH_FIRST, .window = "seven_day", .state = "lasts", .used_ppm = WEEK_USED,
                       .pace_ppm = PACE, .age_s = LIMITS_ASK_S + 1};
    CHECK(test, open_with(CREW_ANTHROPIC) && limits_bench_ask());
    line.reset_us = in_seconds(WEEK_LEFT_S);
    CHECK(test, limits_bench_refuse(BENCH_FIRST, line.reset_us) && limits_bench_see(&line));
    CHECK(test, is_refused(CREW_WINDOW_WEEK));
}

static void t_a_vendor_without_a_whole_limit_gets_no_invented_one(ctest_t *test) {
    CHECK(test, open_with(CREW_GOOGLE) && limits_bench_refuse(BENCH_FIRST, in_seconds(WEEK_LEFT_S)));
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_LIMIT_SEEN), 0);
    CHECK(test, open_with(CREW_OPENCODE) && limits_bench_refuse(BENCH_FIRST, in_seconds(20 * BENCH_DAY_S)));
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_LIMIT_SEEN), 1);
    CHECK(test, is_refused(CREW_WINDOW_MONTH));
}

static void t_an_empty_limit_without_a_reset_is_not_empty_for_ever(ctest_t *test) {
    const limits_account *account;
    CHECK(test, open_with(CREW_OPENCODE) && limits_bench_refuse(BENCH_FIRST, 0));
    CHECK(test, is_refused(CREW_WINDOW_HOURS));
    account = limits_find(limits_bench_book(), BENCH_FIRST);
    CHECK(test, limits_is_empty(account, in_seconds(5 * BENCH_HOUR_S - 1)));
    CHECK(test, !limits_is_empty(account, in_seconds(5 * BENCH_HOUR_S)));
}

CTEST_SUITE("limits_refusal",
            {"a_refusal_goes_to_the_limit_with_its_reset", t_a_refusal_goes_to_the_limit_with_its_reset},
            {"a_week_that_ends_soon_is_not_taken_for_the_short_limit",
             t_a_week_that_ends_soon_is_not_taken_for_the_short_limit},
            {"a_refusal_without_a_reset_goes_to_the_fullest_limit",
             t_a_refusal_without_a_reset_goes_to_the_fullest_limit},
            {"r14_a_refusal_closes_until_the_reset", t_r14_a_refusal_closes_until_the_reset},
            {"the_same_refusal_of_many_runs_is_written_once", t_the_same_refusal_of_many_runs_is_written_once},
            {"an_older_table_does_not_lift_a_refusal", t_an_older_table_does_not_lift_a_refusal},
            {"a_vendor_without_a_whole_limit_gets_no_invented_one",
             t_a_vendor_without_a_whole_limit_gets_no_invented_one},
            {"an_empty_limit_without_a_reset_is_not_empty_for_ever",
             t_an_empty_limit_without_a_reset_is_not_empty_for_ever})
