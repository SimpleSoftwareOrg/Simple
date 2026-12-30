#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/costs/tests/costs_bench.h"

static const int64_t hour_s = 3600;
static const int64_t week_s = 604800;

static bool week_at(uint32_t used_ppm) {
    bench_limit_spec spec = {.account = BENCH_ACCOUNT, .window = CREW_WINDOW_WEEK, .used_ppm = used_ppm,
                             .known = CREW_LIMIT_KNOWN_USED};
    return costs_bench_limit(&spec);
}

static bool week_until(uint32_t used_ppm, int64_t reset_s) {
    bench_limit_spec spec = {.account = BENCH_ACCOUNT, .window = CREW_WINDOW_WEEK, .used_ppm = used_ppm,
                             .resets_us = BENCH_START_US + reset_s * BENCH_SECOND_US,
                             .known = CREW_LIMIT_KNOWN_USED | CREW_LIMIT_KNOWN_RESET};
    return costs_bench_limit(&spec);
}

static bool group_at(uint8_t window, uint8_t group, uint32_t used_ppm) {
    bench_limit_spec spec = {.account = BENCH_ACCOUNT, .window = window, .group = group, .used_ppm = used_ppm,
                             .known = CREW_LIMIT_KNOWN_USED};
    return costs_bench_limit(&spec);
}

static uint64_t start_on(uint64_t account, uint8_t program, const char *model) {
    bench_given_spec given = {.item = BENCH_ITEM, .goal = BENCH_GOAL, .account = account, .person = BENCH_PERSON,
                              .job = CREW_JOB_CODER, .program = program, .model = model};
    return costs_bench_given(&given);
}

static uint64_t start_run(void) {
    return start_on(BENCH_ACCOUNT, CREW_CLAUDE_CODE, "m");
}

static bool end_priced(uint64_t run, uint64_t list_price) {
    crew_seat_cost cost = {.run = run, .item = BENCH_ITEM, .goal = BENCH_GOAL, .account = BENCH_ACCOUNT,
                           .list_price = list_price, .known = CREW_COST_KNOWN_PRICE};
    return costs_bench_fold_cost(&cost) && costs_bench_ended(run, BENCH_ACCOUNT, 100);
}

static uint64_t priced_run(uint64_t list_price) {
    uint64_t run = start_run();
    return end_priced(run, list_price) ? run : 0;
}

static uint32_t share_of(uint64_t run) {
    costs_run_view view;
    return costs_run_view_of(costs_bench_book(), run, &view) ? view.share_ppm : 0;
}

static uint64_t not_explained(uint8_t group) {
    costs_window_key key = {.account = BENCH_ACCOUNT, .window = CREW_WINDOW_WEEK, .limit_group = group};
    return costs_not_explained_ppm(costs_bench_book(), key);
}

static uint64_t goal_used(void) {
    return costs_find_goal(costs_bench_book(), BENCH_GOAL)->used_ppm;
}

static void t_a_fall_without_a_reset_forgets_the_old_one(ctest_t *test) {
    uint64_t first;
    uint64_t second;
    CHECK(test, costs_bench_open() && week_until(100000, hour_s));
    first = priced_run(100000);
    CHECK(test, week_at(20000));
    CHECK_EQ_U64(test, share_of(first), 20000);
    second = priced_run(100000);
    CHECK(test, week_until(30000, hour_s + week_s));
    CHECK_EQ_U64(test, share_of(second), 10000);
    CHECK_EQ_U64(test, goal_used(), 30000);
    CHECK(test, costs_bench_folds_again());
}

static void t_a_still_meter_tells_its_reset(ctest_t *test) {
    uint64_t run;
    CHECK(test, costs_bench_open() && week_at(100000) && week_until(100000, hour_s));
    run = priced_run(100000);
    CHECK(test, week_until(120000, hour_s + week_s));
    CHECK_EQ_U64(test, share_of(run), 120000);
    CHECK(test, costs_bench_folds_again());
}

static void t_a_reset_is_a_move_of_an_hour(ctest_t *test) {
    uint64_t run;
    CHECK(test, costs_bench_open() && week_until(800000, week_s));
    run = priced_run(100000);
    CHECK(test, week_until(810000, week_s + hour_s - 1));
    CHECK_EQ_U64(test, share_of(run), 10000);
    run = priced_run(100000);
    CHECK(test, week_until(820000, week_s + 2 * hour_s - 1));
    CHECK_EQ_U64(test, share_of(run), 820000);
    CHECK(test, costs_bench_folds_again());
}

static void t_small_moves_do_not_add_up(ctest_t *test) {
    uint64_t run;
    CHECK(test, costs_bench_open() && week_until(100000, week_s));
    run = priced_run(100000);
    CHECK(test, week_until(100000, week_s + 2400) && week_until(120000, week_s + 4800));
    CHECK_EQ_U64(test, share_of(run), 20000);
    CHECK(test, costs_bench_folds_again());
}

static void t_an_earlier_reset_is_not_taken(ctest_t *test) {
    uint64_t run;
    CHECK(test, costs_bench_open() && week_until(100000, week_s));
    run = priced_run(100000);
    CHECK(test, week_until(100000, week_s - hour_s) && week_until(120000, week_s));
    CHECK_EQ_U64(test, share_of(run), 20000);
    CHECK(test, costs_bench_folds_again());
}

static void t_a_reset_to_a_little_less_counts(ctest_t *test) {
    uint64_t run;
    CHECK(test, costs_bench_open() && week_until(100000, hour_s));
    run = priced_run(100000);
    CHECK(test, week_until(95000, hour_s + week_s));
    CHECK_EQ_U64(test, share_of(run), 95000);
    CHECK_EQ_U64(test, not_explained(0), 0);
    CHECK(test, costs_bench_folds_again());
}

static void check_not_explained_at(ctest_t *test, uint32_t used_ppm, uint64_t expected) {
    CHECK(test, week_at(used_ppm));
    CHECK_EQ_U64(test, not_explained(0), expected);
}

static void t_the_rise_of_a_running_run_waits_for_its_end(ctest_t *test) {
    uint64_t run;
    CHECK(test, costs_bench_open() && week_at(90000) && week_at(100000));
    CHECK_EQ_U64(test, not_explained(0), 10000);
    run = start_run();
    CHECK(test, start_on(BENCH_OTHER_ACCOUNT, CREW_CLAUDE_CODE, "m") != 0);
    check_not_explained_at(test, 130000, 10000);
    check_not_explained_at(test, 150000, 10000);
    check_not_explained_at(test, 145000, 10000);
    CHECK(test, end_priced(run, 100000));
    check_not_explained_at(test, 160000, 10000);
    CHECK_EQ_U64(test, share_of(run), 60000);
    check_not_explained_at(test, 170000, 20000);
    CHECK(test, costs_bench_folds_again());
}

static void t_the_ended_run_gets_the_rise_beside_a_working_one(ctest_t *test) {
    uint64_t ended;
    uint64_t working;
    CHECK(test, costs_bench_open() && week_at(0));
    working = start_run();
    ended = priced_run(100000);
    CHECK(test, week_at(20000));
    CHECK_EQ_U64(test, share_of(ended), 20000);
    CHECK(test, end_priced(working, 100000) && week_at(30000));
    CHECK_EQ_U64(test, share_of(working), 10000);
    CHECK(test, costs_bench_folds_again());
}

static void t_a_reset_books_what_waited(ctest_t *test) {
    uint64_t run;
    CHECK(test, costs_bench_open() && week_until(100000, hour_s));
    run = start_run();
    CHECK(test, week_at(150000) && week_at(120000));
    CHECK_EQ_U64(test, not_explained(0), 50000);
    CHECK(test, week_until(125000, hour_s) && week_until(130000, hour_s + week_s));
    CHECK_EQ_U64(test, not_explained(0), 175000);
    CHECK(test, end_priced(run, 100000) && week_until(140000, hour_s + week_s));
    CHECK_EQ_U64(test, share_of(run), 140000);
    CHECK_EQ_U64(test, not_explained(0), 175000);
    CHECK(test, costs_bench_folds_again());
}

static void t_only_the_whole_limit_gives_the_share(ctest_t *test) {
    uint64_t run;
    CHECK(test, costs_bench_open());
    CHECK(test, group_at(CREW_WINDOW_WEEK, 0, 100000) && group_at(CREW_WINDOW_WEEK, 1, 300000));
    run = priced_run(100000);
    CHECK(test, group_at(CREW_WINDOW_WEEK, 1, 350000));
    CHECK_EQ_U64(test, share_of(run), UINT32_MAX);
    CHECK(test, group_at(CREW_WINDOW_WEEK, 0, 120000));
    CHECK_EQ_U64(test, share_of(run), 20000);
    CHECK(test, group_at(CREW_WINDOW_WEEK, 1, 390000));
    CHECK_EQ_U64(test, share_of(run), 20000);
    CHECK_EQ_U64(test, goal_used(), 20000);
    CHECK_EQ_U64(test, not_explained(1), 40000);
    CHECK(test, costs_bench_folds_again());
}

static void t_a_google_run_counts_for_its_models(ctest_t *test) {
    uint64_t gemini;
    uint64_t other;
    CHECK(test, costs_bench_open());
    CHECK(test, group_at(CREW_WINDOW_WEEK, CREW_LIMIT_GOOGLE_GEMINI, 0));
    CHECK(test, group_at(CREW_WINDOW_WEEK, CREW_LIMIT_GOOGLE_OTHERS, 0));
    gemini = start_on(BENCH_ACCOUNT, CREW_ANTIGRAVITY, "gemini-invented");
    CHECK(test, end_priced(gemini, 100000) && group_at(CREW_WINDOW_WEEK, CREW_LIMIT_GOOGLE_OTHERS, 30000));
    CHECK_EQ_U64(test, not_explained(CREW_LIMIT_GOOGLE_OTHERS), 30000);
    CHECK_EQ_U64(test, share_of(gemini), UINT32_MAX);
    other = start_on(BENCH_ACCOUNT, CREW_ANTIGRAVITY, "geminX-invented");
    CHECK(test, end_priced(other, 100000));
    CHECK(test, group_at(CREW_WINDOW_WEEK, CREW_LIMIT_GOOGLE_GEMINI, 20000));
    CHECK(test, group_at(CREW_WINDOW_WEEK, CREW_LIMIT_GOOGLE_OTHERS, 40000));
    CHECK_EQ_U64(test, share_of(gemini), 20000);
    CHECK_EQ_U64(test, share_of(other), 10000);
    CHECK_EQ_U64(test, goal_used(), 30000);
    CHECK(test, costs_bench_folds_again());
}

static void t_a_price_above_the_limit_is_not_known(ctest_t *test) {
    uint64_t largest;
    uint64_t above;
    uint64_t later;
    CHECK(test, costs_bench_open() && week_at(0));
    largest = priced_run(SHARESPLIT_PRICE_MOST);
    CHECK(test, week_at(20000));
    CHECK_EQ_U64(test, share_of(largest), 20000);
    above = priced_run(SHARESPLIT_PRICE_MOST + 1);
    CHECK(test, week_at(40000));
    CHECK_EQ_U64(test, share_of(above), UINT32_MAX);
    CHECK_EQ_U64(test, costs_find_run(costs_bench_book(), above)->share_missing, 1);
    CHECK_EQ_U64(test, not_explained(0), 20000);
    later = priced_run(100000);
    CHECK(test, week_at(60000));
    CHECK_EQ_U64(test, share_of(later), 20000);
    CHECK_EQ_U64(test, costs_bench_book()->refused_splits, 0);
    CHECK(test, costs_bench_folds_again());
}

static void t_a_sum_above_the_limit_waits(ctest_t *test) {
    uint64_t runs[3];
    CHECK(test, costs_bench_open() && week_at(0));
    runs[0] = priced_run(SHARESPLIT_PRICE_MOST - 100000);
    runs[1] = priced_run(100000);
    runs[2] = priced_run(1);
    CHECK(test, week_at(20000));
    CHECK_EQ_U64(test, (uint64_t)share_of(runs[0]) + share_of(runs[1]), 20000);
    CHECK_EQ_U64(test, share_of(runs[2]), UINT32_MAX);
    CHECK(test, week_at(30000));
    CHECK_EQ_U64(test, share_of(runs[2]), 10000);
    CHECK_EQ_U64(test, costs_bench_book()->refused_splits, 0);
    CHECK(test, costs_bench_folds_again());
}

CTEST_SUITE("costs_meter",
            {"a_fall_without_a_reset_forgets_the_old_one", t_a_fall_without_a_reset_forgets_the_old_one},
            {"a_still_meter_tells_its_reset", t_a_still_meter_tells_its_reset},
            {"a_reset_is_a_move_of_an_hour", t_a_reset_is_a_move_of_an_hour},
            {"small_moves_do_not_add_up", t_small_moves_do_not_add_up},
            {"an_earlier_reset_is_not_taken", t_an_earlier_reset_is_not_taken},
            {"a_reset_to_a_little_less_counts", t_a_reset_to_a_little_less_counts},
            {"the_rise_of_a_running_run_waits_for_its_end", t_the_rise_of_a_running_run_waits_for_its_end},
            {"the_ended_run_gets_the_rise_beside_a_working_one", t_the_ended_run_gets_the_rise_beside_a_working_one},
            {"a_reset_books_what_waited", t_a_reset_books_what_waited},
            {"only_the_whole_limit_gives_the_share", t_only_the_whole_limit_gives_the_share},
            {"a_google_run_counts_for_its_models", t_a_google_run_counts_for_its_models},
            {"a_price_above_the_limit_is_not_known", t_a_price_above_the_limit_is_not_known},
            {"a_sum_above_the_limit_waits", t_a_sum_above_the_limit_waits})
