#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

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

static bool see_pair(const bench_line *pair) {
    if (!limits_bench_ask()) return false;
    for (uint32_t index = 0; index < 2; index++) {
        bench_line line = pair[index];
        line.account = BENCH_FIRST;
        if (line.state == NULL) line.state = "lasts";
        line.pace_ppm = PACE;
        limits_bench_line(&line);
    }
    return limits_bench_read();
}

static bool see_and_refuse(const bench_line *pair) {
    return see_pair(pair) && limits_bench_refuse(BENCH_FIRST, pair[0].reset_us);
}

static bool open_with(uint8_t vendor) {
    return limits_bench_open() && limits_bench_add(BENCH_FIRST, BENCH_PERSON, vendor);
}

static bool is_group_refused(uint8_t window, uint8_t group) {
    const limits_row *row = limits_bench_row(BENCH_FIRST, window, group);
    return row != NULL && limits_refusal(row).answered && row->seen.state == CREW_LIMIT_EMPTY &&
           row->seen.source == CREW_FROM_REFUSAL;
}

static bool is_refused(uint8_t window) {
    return is_group_refused(window, CREW_LIMIT_WHOLE_ACCOUNT);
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

static void t_two_refusals_without_a_reset_close_one_limit(ctest_t *test) {
    CHECK(test, open_and_see(HOURS_USED));
    for (uint32_t run = 0; run < 5; run++) {
        CHECK(test, limits_bench_refuse(BENCH_FIRST, 0));
        limits_bench_pass(BENCH_MINUTE_S);
    }
    CHECK(test, is_refused(CREW_WINDOW_HOURS) && !is_refused(CREW_WINDOW_WEEK));
    CHECK_EQ_U64(test, limits_bench_total(CREW_KIND_LIMIT_SEEN), 3);
}

static void t_a_refusal_without_a_reset_keeps_the_known_end(ctest_t *test) {
    int64_t reset_us;
    CHECK(test, open_and_see(WEEK_USED / 2));
    reset_us = in_seconds(HOURS_LEFT_S);
    CHECK(test, limits_bench_refuse(BENCH_FIRST, reset_us) && limits_bench_refuse(BENCH_FIRST, 0));
    CHECK_EQ_U64(test, limits_bench_total(CREW_KIND_LIMIT_SEEN), 3);
    CHECK(test, see_both(reset_us, in_seconds(WEEK_LEFT_S), WEEK_USED / 2) && limits_bench_refuse(BENCH_FIRST, 0));
    CHECK(test, is_refused(CREW_WINDOW_HOURS) && !is_refused(CREW_WINDOW_WEEK));
    CHECK_EQ_I64(test, limits_bench_row(BENCH_FIRST, CREW_WINDOW_HOURS, 0)->refused_until_us, reset_us);
}

static void t_a_limit_that_is_open_again_is_not_the_fullest(ctest_t *test) {
    CHECK(test, open_with(CREW_ANTHROPIC) && limits_bench_refuse(BENCH_FIRST, in_seconds(BENCH_MINUTE_S)));
    CHECK(test, limits_bench_refuse(BENCH_FIRST, in_seconds(WEEK_LEFT_S)));
    limits_bench_pass(BENCH_MINUTE_S);
    CHECK(test, limits_bench_refuse(BENCH_FIRST, 0));
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_LIMIT_SEEN), 0);
}

static bool is_nearest_refused(int64_t reset_us, uint8_t group, uint8_t other) {
    return limits_bench_refuse(BENCH_FIRST, reset_us) && is_group_refused(CREW_WINDOW_HOURS, group) &&
           !is_group_refused(CREW_WINDOW_HOURS, other);
}

static void t_the_nearest_reset_is_meant(ctest_t *test) {
    static const uint32_t shares[] = {BENCH_POINT, HOURS_USED};
    for (uint32_t index = 0; index < 4; index++) {
        bench_line pair[] = {{.window = "3p-5h", .used_ppm = shares[index / 2]},
                             {.window = "gemini-5h", .used_ppm = shares[1 - index / 2]}};
        CHECK(test, open_with(CREW_GOOGLE));
        pair[0].reset_us = in_seconds(HOURS_LEFT_S);
        pair[1].reset_us = in_seconds(HOURS_LEFT_S + BENCH_HOUR_S / 2);
        CHECK(test, see_pair(pair));
        if (index % 2 == 0) CHECK(test, is_nearest_refused(pair[0].reset_us, CREW_LIMIT_GOOGLE_OTHERS, CREW_LIMIT_GOOGLE_GEMINI));
        if (index % 2 == 1) CHECK(test, is_nearest_refused(pair[1].reset_us, CREW_LIMIT_GOOGLE_GEMINI, CREW_LIMIT_GOOGLE_OTHERS));
    }
}

static void t_of_two_limits_with_one_reset_the_fullest_is_meant(ctest_t *test) {
    static const int64_t shakes_s[] = {0, 5, -5};
    for (uint32_t index = 0; index < sizeof shakes_s / sizeof shakes_s[0]; index++) {
        bench_line pair[] = {{.window = "seven_day", .used_ppm = WEEK_USED},
                             {.window = "seven_day_overage_included", .used_ppm = HOURS_USED}};
        int64_t reset_us;
        CHECK(test, open_with(CREW_ANTHROPIC));
        reset_us = in_seconds(WEEK_LEFT_S);
        pair[0].reset_us = reset_us;
        pair[1].reset_us = in_seconds(WEEK_LEFT_S + shakes_s[index]);
        CHECK(test, see_pair(pair));
        CHECK(test, limits_bench_refuse(BENCH_FIRST, reset_us) && limits_bench_refuse(BENCH_FIRST, reset_us));
        CHECK(test, is_group_refused(CREW_WINDOW_WEEK, CREW_LIMIT_ANTHROPIC_OVERAGE) && !is_refused(CREW_WINDOW_WEEK));
        CHECK_EQ_U64(test, limits_bench_total(CREW_KIND_LIMIT_SEEN), 3);
    }
}

static const limits_row *row_named(const char *window) {
    static const struct {
        const char *name;
        uint8_t window;
        uint8_t group;
    } rows[] = {{"3p-5h", CREW_WINDOW_HOURS, CREW_LIMIT_GOOGLE_OTHERS},
                {"gemini-5h", CREW_WINDOW_HOURS, CREW_LIMIT_GOOGLE_GEMINI},
                {"seven_day", CREW_WINDOW_WEEK, CREW_LIMIT_WHOLE_ACCOUNT},
                {"seven_day_overage_included", CREW_WINDOW_WEEK, CREW_LIMIT_ANTHROPIC_OVERAGE}};
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        if (strcmp(rows[index].name, window) == 0) return limits_bench_row(BENCH_FIRST, rows[index].window, rows[index].group);
    }
    return NULL;
}

static bool is_until(const char *window, int64_t until_us) {
    const limits_row *row = row_named(window);
    return row != NULL && row->refused_until_us == until_us;
}

typedef struct other_reset_case {
    const char *windows[2];
    int64_t closed_s;
    int64_t open_s;
    int64_t second_s;
    uint32_t open_used_ppm;
    uint8_t closed;
    uint8_t vendor;
} other_reset_case;

static void check_other_reset(ctest_t *test, const other_reset_case *now) {
    bench_line pair[] = {{.window = now->windows[0]}, {.window = now->windows[1]}};
    bench_line *closed = &pair[now->closed];
    bench_line *open = &pair[1 - now->closed];
    int64_t second_us;
    CHECK(test, open_with(now->vendor));
    closed->used_ppm = HOURS_USED;
    closed->reset_us = in_seconds(now->closed_s);
    open->used_ppm = now->open_used_ppm;
    open->reset_us = now->open_s == 0 ? 0 : in_seconds(now->open_s);
    CHECK(test, see_pair(pair) && limits_bench_refuse(BENCH_FIRST, closed->reset_us));
    limits_bench_pass(BENCH_HOUR_S / 3);
    second_us = in_seconds(now->second_s);
    CHECK(test, limits_bench_refuse(BENCH_FIRST, second_us) && limits_bench_refuse(BENCH_FIRST, closed->reset_us));
    CHECK(test, limits_bench_refuse(BENCH_FIRST, second_us) && is_until(open->window, second_us));
    CHECK(test, is_until(closed->window, closed->reset_us));
    CHECK_EQ_U64(test, limits_bench_total(CREW_KIND_LIMIT_SEEN), 4);
}

static void t_a_refusal_with_another_reset_does_not_move_a_known_end(ctest_t *test) {
    static const other_reset_case cases[] = {
        {{"3p-5h", "gemini-5h"}, HOURS_LEFT_S, 600, 5 * BENCH_HOUR_S, 10 * BENCH_POINT, 0, CREW_GOOGLE},
        {{"3p-5h", "gemini-5h"}, HOURS_LEFT_S, 0, 5 * BENCH_HOUR_S, 0, 0, CREW_GOOGLE},
        {{"3p-5h", "gemini-5h"}, HOURS_LEFT_S, 600, 5 * BENCH_HOUR_S, 0, 1, CREW_GOOGLE},
        {{"3p-5h", "gemini-5h"}, HOURS_LEFT_S, 0, HOURS_LEFT_S + BENCH_HOUR_S * 2 / 3, 0, 0, CREW_GOOGLE},
        {{"seven_day", "seven_day_overage_included"}, WEEK_LEFT_S, 0, 7 * BENCH_DAY_S, BENCH_POINT, 0, CREW_ANTHROPIC}};
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) check_other_reset(test, &cases[index]);
}

static void t_the_end_from_a_table_is_known_too(ctest_t *test) {
    bench_line pair[] = {{.window = "3p-5h", .state = "empty"}, {.window = "gemini-5h", .used_ppm = 10 * BENCH_POINT}};
    CHECK(test, open_with(CREW_GOOGLE));
    pair[0].reset_us = in_seconds(HOURS_LEFT_S);
    pair[1].reset_us = in_seconds(BENCH_HOUR_S / 6);
    CHECK(test, see_pair(pair));
    limits_bench_pass(BENCH_HOUR_S / 3);
    CHECK(test, limits_bench_refuse(BENCH_FIRST, in_seconds(5 * BENCH_HOUR_S)));
    CHECK(test, is_until("3p-5h", 0) && is_until("gemini-5h", in_seconds(5 * BENCH_HOUR_S)));
    CHECK(test, is_group_refused(CREW_WINDOW_HOURS, CREW_LIMIT_GOOGLE_GEMINI));
}

typedef struct open_case {
    int64_t resets_s[2];
    int64_t second_s;
    uint8_t meant;
} open_case;

static const char *const two_windows[] = {"3p-5h", "gemini-5h"};

static void check_open(ctest_t *test, const open_case *now, uint32_t first) {
    static const uint32_t shares[] = {HOURS_USED, BENCH_POINT};
    bench_line pair[2] = {0};
    int64_t second_us;
    CHECK(test, open_with(CREW_GOOGLE));
    for (uint32_t index = 0; index < 2; index++) {
        int64_t reset_s = now->resets_s[index];
        pair[index ^ first] = (bench_line){.window = two_windows[index ^ first], .used_ppm = shares[index],
                                           .reset_us = reset_s == 0 ? 0 : in_seconds(reset_s)};
    }
    CHECK(test, see_pair(pair));
    limits_bench_pass(BENCH_MINUTE_S);
    second_us = in_seconds(now->second_s - BENCH_MINUTE_S);
    CHECK(test, limits_bench_refuse(BENCH_FIRST, second_us));
    CHECK(test, is_until(two_windows[now->meant ^ first], second_us));
    CHECK(test, is_until(two_windows[now->meant ^ first ^ 1u], 0));
}

static void t_an_open_limit_with_another_reset_comes_after_one_that_fits(ctest_t *test) {
    static const open_case cases[] = {{{HOURS_LEFT_S, 0}, HOURS_LEFT_S + BENCH_HOUR_S, 1},
                                      {{4 * BENCH_HOUR_S, 0}, HOURS_LEFT_S, 1},
                                      {{0, HOURS_LEFT_S}, 4 * BENCH_HOUR_S, 0},
                                      {{BENCH_MINUTE_S, 0}, 4 * BENCH_HOUR_S, 0},
                                      {{BENCH_HOUR_S, HOURS_LEFT_S}, 4 * BENCH_HOUR_S, 0}};
    for (uint32_t index = 0; index < 2 * sizeof cases / sizeof cases[0]; index++) {
        check_open(test, &cases[index / 2], index % 2);
    }
}

static void t_an_open_limit_comes_before_an_empty_one_with_another_end(ctest_t *test) {
    bench_line pair[] = {{.window = "3p-5h", .state = "empty"}, {.window = "gemini-5h", .used_ppm = BENCH_POINT}};
    CHECK(test, open_with(CREW_GOOGLE));
    pair[0].reset_us = in_seconds(HOURS_LEFT_S);
    pair[1].reset_us = in_seconds(HOURS_LEFT_S + BENCH_MINUTE_S);
    CHECK(test, see_pair(pair) && limits_bench_refuse(BENCH_FIRST, in_seconds(5 * BENCH_HOUR_S)));
    CHECK(test, is_until("3p-5h", 0) && is_until("gemini-5h", in_seconds(5 * BENCH_HOUR_S)));
}

typedef struct empty_case {
    int64_t second_s;
    int64_t ends_s[2];
    uint32_t written;
} empty_case;

static void check_empty(ctest_t *test, const empty_case *now, uint32_t first) {
    bench_line pair[] = {{.window = two_windows[0]}, {.window = two_windows[1]}};
    int64_t start_us;
    CHECK(test, open_with(CREW_GOOGLE));
    start_us = limits_bench_now();
    pair[first].reset_us = in_seconds(HOURS_LEFT_S);
    pair[1 - first].reset_us = in_seconds(4 * BENCH_HOUR_S);
    CHECK(test, see_and_refuse(pair) && limits_bench_refuse(BENCH_FIRST, pair[1].reset_us));
    CHECK(test, limits_bench_refuse(BENCH_FIRST, in_seconds(now->second_s)));
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_LIMIT_SEEN), now->written);
    CHECK(test, is_until(two_windows[first], start_us + now->ends_s[0] * BENCH_SECOND_US));
    CHECK(test, is_until(two_windows[1 - first], start_us + now->ends_s[1] * BENCH_SECOND_US));
}

static void t_when_all_are_empty_no_end_comes_earlier(ctest_t *test) {
    static const empty_case cases[] = {{BENCH_HOUR_S, {HOURS_LEFT_S, 4 * BENCH_HOUR_S}, 0},
                                       {3 * BENCH_HOUR_S, {3 * BENCH_HOUR_S, 4 * BENCH_HOUR_S}, 1},
                                       {5 * BENCH_HOUR_S, {HOURS_LEFT_S, 5 * BENCH_HOUR_S}, 1}};
    for (uint32_t index = 0; index < 2 * sizeof cases / sizeof cases[0]; index++) {
        check_empty(test, &cases[index / 2], index % 2);
    }
}

static void t_a_refusal_near_the_known_end_stays_with_its_limit(ctest_t *test) {
    bench_line pair[] = {{.window = "3p-5h", .used_ppm = HOURS_USED}, {.window = "gemini-5h", .used_ppm = BENCH_POINT}};
    int64_t reset_us;
    CHECK(test, open_with(CREW_GOOGLE));
    reset_us = in_seconds(HOURS_LEFT_S + 2 * BENCH_HOUR_S);
    pair[0].reset_us = reset_us;
    CHECK(test, see_and_refuse(pair) && is_until("3p-5h", reset_us));
    pair[0].reset_us = in_seconds(HOURS_LEFT_S);
    CHECK(test, see_pair(pair) && limits_bench_refuse(BENCH_FIRST, reset_us - BENCH_HOUR_S * BENCH_SECOND_US + 1));
    CHECK(test, is_until("3p-5h", reset_us - BENCH_HOUR_S * BENCH_SECOND_US + 1) && is_until("gemini-5h", 0));
}

static void t_an_empty_limit_without_a_known_end_takes_the_reset(ctest_t *test) {
    bench_line pair[] = {{.window = "3p-5h", .used_ppm = HOURS_USED}, {.window = "gemini-5h", .used_ppm = BENCH_POINT}};
    CHECK(test, open_with(CREW_GOOGLE) && see_pair(pair) && limits_bench_refuse(BENCH_FIRST, 0));
    CHECK(test, limits_bench_refuse(BENCH_FIRST, in_seconds(HOURS_LEFT_S)));
    CHECK(test, is_until("3p-5h", in_seconds(HOURS_LEFT_S)) && is_until("gemini-5h", 0));
}

static void t_the_largest_share_is_the_fullest(ctest_t *test) {
    bench_line pair[] = {{.window = "3p-5h", .used_ppm = BENCH_POINT}, {.window = "gemini-5h", .used_ppm = UINT32_MAX}};
    CHECK(test, open_with(CREW_GOOGLE) && see_pair(pair) && limits_bench_refuse(BENCH_FIRST, 0));
    CHECK(test, is_group_refused(CREW_WINDOW_HOURS, CREW_LIMIT_GOOGLE_GEMINI));
}

static void check_new_reset(ctest_t *test, uint32_t week_used_ppm, uint32_t overage_used_ppm, bool is_week_meant) {
    bench_line pair[] = {{.window = "seven_day", .used_ppm = week_used_ppm},
                         {.window = "seven_day_overage_included", .used_ppm = overage_used_ppm}};
    int64_t first_us;
    CHECK(test, open_with(CREW_ANTHROPIC));
    first_us = in_seconds(WEEK_LEFT_S);
    pair[0].reset_us = first_us;
    CHECK(test, see_and_refuse(pair) && is_until("seven_day", first_us));
    pair[0].reset_us = in_seconds(7 * BENCH_DAY_S);
    pair[1].reset_us = pair[0].reset_us;
    CHECK(test, see_and_refuse(pair));
    CHECK(test, is_until("seven_day", is_week_meant ? pair[0].reset_us : first_us));
    CHECK(test, is_until("seven_day_overage_included", is_week_meant ? 0 : pair[0].reset_us));
}

static void t_after_a_new_reset_the_shares_count_again(ctest_t *test) {
    check_new_reset(test, WEEK_USED, HOURS_USED, false);
    check_new_reset(test, HOURS_USED, WEEK_USED, true);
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
            {"two_refusals_without_a_reset_close_one_limit", t_two_refusals_without_a_reset_close_one_limit},
            {"a_refusal_without_a_reset_keeps_the_known_end", t_a_refusal_without_a_reset_keeps_the_known_end},
            {"a_limit_that_is_open_again_is_not_the_fullest", t_a_limit_that_is_open_again_is_not_the_fullest},
            {"the_nearest_reset_is_meant", t_the_nearest_reset_is_meant},
            {"of_two_limits_with_one_reset_the_fullest_is_meant",
             t_of_two_limits_with_one_reset_the_fullest_is_meant},
            {"a_refusal_with_another_reset_does_not_move_a_known_end",
             t_a_refusal_with_another_reset_does_not_move_a_known_end},
            {"the_end_from_a_table_is_known_too", t_the_end_from_a_table_is_known_too},
            {"an_open_limit_with_another_reset_comes_after_one_that_fits",
             t_an_open_limit_with_another_reset_comes_after_one_that_fits},
            {"an_open_limit_comes_before_an_empty_one_with_another_end",
             t_an_open_limit_comes_before_an_empty_one_with_another_end},
            {"when_all_are_empty_no_end_comes_earlier", t_when_all_are_empty_no_end_comes_earlier},
            {"a_refusal_near_the_known_end_stays_with_its_limit",
             t_a_refusal_near_the_known_end_stays_with_its_limit},
            {"an_empty_limit_without_a_known_end_takes_the_reset",
             t_an_empty_limit_without_a_known_end_takes_the_reset},
            {"the_largest_share_is_the_fullest", t_the_largest_share_is_the_fullest},
            {"after_a_new_reset_the_shares_count_again", t_after_a_new_reset_the_shares_count_again},
            {"an_older_table_does_not_lift_a_refusal", t_an_older_table_does_not_lift_a_refusal},
            {"a_vendor_without_a_whole_limit_gets_no_invented_one",
             t_a_vendor_without_a_whole_limit_gets_no_invented_one},
            {"an_empty_limit_without_a_reset_is_not_empty_for_ever",
             t_an_empty_limit_without_a_reset_is_not_empty_for_ever})
