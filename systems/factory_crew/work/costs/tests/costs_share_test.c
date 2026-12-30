#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/costs/tests/costs_bench.h"

static bool send_limit(uint64_t account, uint8_t window, uint32_t used_ppm, uint8_t known) {
    bench_limit_spec spec = {.account = account, .window = window, .used_ppm = used_ppm, .known = known};
    return costs_bench_limit(&spec);
}

static uint64_t seed_priced_run(uint64_t item, uint64_t price, uint64_t tokens) {
    bench_given_spec given = {.item = item, .goal = BENCH_GOAL, .account = BENCH_ACCOUNT,
                              .person = BENCH_PERSON, .job = CREW_JOB_CODER};
    uint64_t run = costs_bench_given(&given);
    crew_seat_cost cost = {.run = run, .item = item, .goal = BENCH_GOAL, .account = BENCH_ACCOUNT,
                           .list_price = price, .known = CREW_COST_KNOWN_PRICE};
    if (run == 0 || !costs_bench_fold_cost(&cost)) return 0;
    return costs_bench_ended(run, BENCH_ACCOUNT, tokens) ? run : 0;
}

static void check_run_share(ctest_t *test, uint64_t run, uint32_t share_ppm) {
    costs_run_view view;
    CHECK(test, costs_run_view_of(costs_bench_book(), run, &view));
    CHECK_EQ_U64(test, view.share_ppm, share_ppm);
}

static void t_the_later_share_replaces_and_does_not_add(ctest_t *test) {
    crew_seat_cost second;
    crew_seat_cost emitted;
    uint64_t run;
    CHECK(test, costs_bench_open());
    CHECK(test, send_limit(BENCH_ACCOUNT, CREW_WINDOW_WEEK, 10 * BENCH_POINT, CREW_LIMIT_KNOWN_USED));
    run = seed_priced_run(BENCH_ITEM, 500000, 1200);
    CHECK(test, run != 0 && costs_bench_count(CREW_KIND_SEAT_COST) == 1);
    CHECK(test, costs_bench_output(CREW_KIND_SEAT_COST, 0, &emitted, sizeof emitted));
    CHECK_EQ_U64(test, emitted.known & CREW_COST_KNOWN_SHARE, 0);
    CHECK(test, send_limit(BENCH_ACCOUNT, CREW_WINDOW_WEEK, 12 * BENCH_POINT, CREW_LIMIT_KNOWN_USED));
    CHECK(test, costs_bench_output(CREW_KIND_SEAT_COST, 0, &emitted, sizeof emitted));
    CHECK_EQ_U64(test, emitted.share_ppm, 2 * BENCH_POINT);
    second = (crew_seat_cost){.run = run, .item = BENCH_ITEM, .goal = BENCH_GOAL, .account = BENCH_ACCOUNT,
                              .list_price = 500000, .share_ppm = 15000,
                              .known = CREW_COST_KNOWN_PRICE | CREW_COST_KNOWN_SHARE};
    CHECK(test, costs_bench_fold_cost(&second));
    check_run_share(test, run, 15000);
    CHECK_EQ_U64(test, costs_find_goal(costs_bench_book(), BENCH_GOAL)->used_ppm, 15000);
    CHECK(test, costs_bench_folds_again());
}

static void check_unpriced_after_move(ctest_t *test, uint64_t run) {
    costs_window_key key = {.account = BENCH_ACCOUNT, .window = CREW_WINDOW_WEEK, .limit_group = 0};
    costs_run_view view;
    const costs_window *window = costs_find_window(costs_bench_book(), key);
    CHECK(test, costs_run_view_of(costs_bench_book(), run, &view));
    CHECK_EQ_U64(test, view.known & CREW_COST_KNOWN_SHARE, 0);
    CHECK_EQ_U64(test, view.share_ppm, UINT32_MAX);
    CHECK_EQ_U64(test, view.share_missing, 1);
    CHECK(test, window != NULL && window->runs_without_price == 1);
    CHECK_EQ_U64(test, costs_not_explained_ppm(costs_bench_book(), key), 2 * BENCH_POINT);
}

static void t_a_run_without_a_known_price_is_named(ctest_t *test) {
    bench_given_spec given = {.item = BENCH_ITEM, .goal = BENCH_GOAL, .account = BENCH_ACCOUNT,
                              .person = BENCH_PERSON, .job = CREW_JOB_CODER};
    costs_run_view view;
    uint64_t run;
    CHECK(test, costs_bench_open());
    CHECK(test, send_limit(BENCH_ACCOUNT, CREW_WINDOW_WEEK, 5 * BENCH_POINT, CREW_LIMIT_KNOWN_USED));
    run = costs_bench_given(&given);
    CHECK(test, costs_bench_ended(run, BENCH_ACCOUNT, 900));
    CHECK(test, costs_run_view_of(costs_bench_book(), run, &view));
    CHECK_EQ_U64(test, view.known & CREW_COST_KNOWN_PRICE, 0);
    CHECK_EQ_U64(test, view.list_price, UINT64_MAX);
    CHECK_EQ_U64(test, view.tokens.ended_total, 900);
    CHECK_EQ_U64(test, costs_find_goal(costs_bench_book(), BENCH_GOAL)->unknown_price_runs, 1);
    CHECK(test, send_limit(BENCH_ACCOUNT, CREW_WINDOW_WEEK, 7 * BENCH_POINT, CREW_LIMIT_KNOWN_USED));
    check_unpriced_after_move(test, run);
    CHECK(test, costs_bench_folds_again());
}

static void t_still_meter_keeps_pending_runs(ctest_t *test) {
    uint64_t run_one;
    uint64_t run_two;
    CHECK(test, costs_bench_open());
    CHECK(test, send_limit(BENCH_ACCOUNT, CREW_WINDOW_WEEK, 10 * BENCH_POINT, CREW_LIMIT_KNOWN_USED));
    run_one = seed_priced_run(BENCH_ITEM, 100000, 100);
    CHECK(test, run_one != 0);
    CHECK(test, send_limit(BENCH_ACCOUNT, CREW_WINDOW_WEEK, 10 * BENCH_POINT, CREW_LIMIT_KNOWN_USED));
    CHECK_EQ_U64(test, costs_bench_count(CREW_KIND_SEAT_COST), 0);
    run_two = seed_priced_run(BENCH_ITEM + 1, 300000, 300);
    CHECK(test, run_two != 0);
    CHECK(test, send_limit(BENCH_ACCOUNT, CREW_WINDOW_WEEK, 14 * BENCH_POINT, CREW_LIMIT_KNOWN_USED));
    CHECK_EQ_U64(test, costs_bench_count(CREW_KIND_SEAT_COST), 2);
    check_run_share(test, run_one, BENCH_POINT);
    check_run_share(test, run_two, 3 * BENCH_POINT);
    CHECK(test, costs_bench_folds_again());
}

static void t_windows_are_separate_and_week_sets_share(ctest_t *test) {
    costs_window_key hours = {.account = BENCH_ACCOUNT, .window = CREW_WINDOW_HOURS, .limit_group = 0};
    costs_window_key week = {.account = BENCH_ACCOUNT, .window = CREW_WINDOW_WEEK, .limit_group = 0};
    costs_run_view view;
    uint64_t run;
    CHECK(test, costs_bench_open());
    CHECK(test, send_limit(BENCH_ACCOUNT, CREW_WINDOW_HOURS, 0, CREW_LIMIT_KNOWN_USED));
    CHECK(test, send_limit(BENCH_ACCOUNT, CREW_WINDOW_WEEK, 0, CREW_LIMIT_KNOWN_USED));
    run = seed_priced_run(BENCH_ITEM, 200000, 500);
    CHECK(test, run != 0);
    CHECK(test, send_limit(BENCH_ACCOUNT, CREW_WINDOW_HOURS, 10 * BENCH_POINT, CREW_LIMIT_KNOWN_USED));
    CHECK_EQ_U64(test, costs_bench_count(CREW_KIND_SEAT_COST), 0);
    CHECK(test, costs_run_view_of(costs_bench_book(), run, &view));
    CHECK_EQ_U64(test, view.known & CREW_COST_KNOWN_SHARE, 0);
    CHECK(test, send_limit(BENCH_ACCOUNT, CREW_WINDOW_WEEK, 2 * BENCH_POINT, CREW_LIMIT_KNOWN_USED));
    check_run_share(test, run, 2 * BENCH_POINT);
    CHECK_EQ_U64(test, costs_not_explained_ppm(costs_bench_book(), hours), 0);
    CHECK_EQ_U64(test, costs_not_explained_ppm(costs_bench_book(), week), 0);
    CHECK(test, costs_bench_folds_again());
}

static void t_reset_and_over_limit_sample(ctest_t *test) {
    costs_window_key week = {.account = BENCH_ACCOUNT, .window = CREW_WINDOW_WEEK, .limit_group = 0};
    int64_t reset_one = BENCH_START_US + 3600 * BENCH_SECOND_US;
    int64_t reset_two = reset_one + 7 * BENCH_DAY_US;
    uint8_t both = CREW_LIMIT_KNOWN_USED | CREW_LIMIT_KNOWN_RESET;
    bench_limit_spec first = {.account = BENCH_ACCOUNT, .window = CREW_WINDOW_WEEK,
                              .used_ppm = 10 * BENCH_POINT, .resets_us = reset_one, .known = both};
    bench_limit_spec second = {.account = BENCH_ACCOUNT, .window = CREW_WINDOW_WEEK,
                               .used_ppm = 12 * BENCH_POINT, .resets_us = reset_two, .known = both};
    bench_limit_spec huge = {.account = BENCH_ACCOUNT, .window = CREW_WINDOW_WEEK,
                             .used_ppm = 500 * BENCH_POINT, .resets_us = reset_two, .known = both};
    bench_limit_spec no_used = {.account = BENCH_ACCOUNT, .window = CREW_WINDOW_WEEK,
                                .used_ppm = 20 * BENCH_POINT, .resets_us = reset_two, .known = CREW_LIMIT_KNOWN_RESET};
    uint64_t run;
    CHECK(test, costs_bench_open() && costs_bench_limit(&first));
    run = seed_priced_run(BENCH_ITEM, 400000, 400);
    CHECK(test, run != 0 && costs_bench_limit(&second));
    check_run_share(test, run, 12 * BENCH_POINT);
    CHECK(test, costs_bench_limit(&huge));
    CHECK_EQ_U64(test, costs_bench_book()->refused_splits, 1);
    CHECK(test, costs_bench_limit(&no_used));
    CHECK_EQ_U64(test, costs_find_window(costs_bench_book(), week)->before_ppm, 12 * BENCH_POINT);
    CHECK(test, costs_bench_folds_again());
}

static void t_pending_65_waits(ctest_t *test) {
    uint64_t run_extra = 0;
    costs_run_view view;
    CHECK(test, costs_bench_open());
    CHECK(test, send_limit(BENCH_ACCOUNT, CREW_WINDOW_WEEK, 0, CREW_LIMIT_KNOWN_USED));
    for (uint32_t index = 0; index < COSTS_BATCH_MOST; index++) {
        CHECK(test, seed_priced_run(BENCH_ITEM + index, 10000, 100) != 0);
    }
    CHECK_EQ_U64(test, costs_bench_book()->overflow_pending, 0);
    run_extra = seed_priced_run(BENCH_ITEM + COSTS_BATCH_MOST, 10000, 100);
    CHECK(test, run_extra != 0);
    CHECK_EQ_U64(test, costs_bench_book()->overflow_pending, 1);
    CHECK(test, send_limit(BENCH_ACCOUNT, CREW_WINDOW_WEEK, 64000, CREW_LIMIT_KNOWN_USED));
    CHECK(test, costs_run_view_of(costs_bench_book(), run_extra, &view));
    CHECK_EQ_U64(test, view.share_ppm, UINT32_MAX);
    CHECK_EQ_U64(test, view.known & CREW_COST_KNOWN_SHARE, 0);
    CHECK(test, send_limit(BENCH_ACCOUNT, CREW_WINDOW_WEEK, 64000 + BENCH_POINT, CREW_LIMIT_KNOWN_USED));
    check_run_share(test, run_extra, BENCH_POINT);
    CHECK(test, costs_bench_folds_again());
}

static void t_huge_baseline_refused(ctest_t *test) {
    uint64_t run;
    CHECK(test, costs_bench_open());
    CHECK(test, send_limit(BENCH_ACCOUNT, CREW_WINDOW_WEEK, 500 * BENCH_POINT, CREW_LIMIT_KNOWN_USED));
    CHECK_EQ_U64(test, costs_bench_book()->refused_splits, 1);
    CHECK(test, send_limit(BENCH_ACCOUNT, CREW_WINDOW_WEEK, 10 * BENCH_POINT, CREW_LIMIT_KNOWN_USED));
    run = seed_priced_run(BENCH_ITEM, 100000, 100);
    CHECK(test, run != 0);
    CHECK(test, send_limit(BENCH_ACCOUNT, CREW_WINDOW_WEEK, 12 * BENCH_POINT, CREW_LIMIT_KNOWN_USED));
    CHECK_EQ_U64(test, costs_bench_book()->refused_splits, 1);
    check_run_share(test, run, 2 * BENCH_POINT);
    CHECK(test, costs_bench_folds_again());
}

static void t_duplicate_ended_keeps_share(ctest_t *test) {
    costs_run_view view;
    uint64_t run;
    CHECK(test, costs_bench_open());
    CHECK(test, send_limit(BENCH_ACCOUNT, CREW_WINDOW_WEEK, 0, CREW_LIMIT_KNOWN_USED));
    run = seed_priced_run(BENCH_ITEM, 100000, 400);
    CHECK(test, run != 0);
    CHECK(test, send_limit(BENCH_ACCOUNT, CREW_WINDOW_WEEK, 2 * BENCH_POINT, CREW_LIMIT_KNOWN_USED));
    check_run_share(test, run, 2 * BENCH_POINT);
    CHECK(test, costs_bench_ended(run, BENCH_ACCOUNT, 999));
    CHECK(test, send_limit(BENCH_ACCOUNT, CREW_WINDOW_WEEK, 5 * BENCH_POINT, CREW_LIMIT_KNOWN_USED));
    check_run_share(test, run, 2 * BENCH_POINT);
    CHECK_EQ_U64(test, costs_find_goal(costs_bench_book(), BENCH_GOAL)->used_ppm, 2 * BENCH_POINT);
    CHECK(test, costs_run_view_of(costs_bench_book(), run, &view));
    CHECK_EQ_U64(test, view.tokens.ended_total, 400);
    CHECK(test, costs_bench_folds_again());
}

CTEST_SUITE("costs_share",
            {"the_later_share_replaces_and_does_not_add", t_the_later_share_replaces_and_does_not_add},
            {"a_run_without_a_known_price_is_named", t_a_run_without_a_known_price_is_named},
            {"still_meter_keeps_pending_runs", t_still_meter_keeps_pending_runs},
            {"windows_are_separate_and_week_sets_share", t_windows_are_separate_and_week_sets_share},
            {"reset_and_over_limit_sample", t_reset_and_over_limit_sample},
            {"pending_65_waits", t_pending_65_waits},
            {"huge_baseline_refused", t_huge_baseline_refused},
            {"duplicate_ended_keeps_share", t_duplicate_ended_keeps_share})
