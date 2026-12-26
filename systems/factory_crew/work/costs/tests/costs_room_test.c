#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/costs/tests/costs_bench.h"

static uint64_t start_run(uint64_t goal, uint8_t job) {
    bench_given_spec given = {.item = goal, .goal = goal, .account = BENCH_ACCOUNT, .person = BENCH_PERSON, .job = job};
    return costs_bench_given(&given);
}

static bool end_goal(uint64_t goal) {
    return costs_bench_ended(start_run(goal, CREW_JOB_CODER), BENCH_ACCOUNT, 5);
}

static bool has_goal(uint64_t goal) {
    return costs_find_goal(costs_bench_book(), goal) != NULL;
}

static bool has_talk(uint64_t talk) {
    costs_figures_view view;
    return costs_talk_of(costs_bench_book(), talk, &view);
}

static void check_goals(ctest_t *test, uint64_t gone, const uint64_t kept[3]) {
    CHECK(test, !has_goal(gone));
    for (uint32_t index = 0; index < 3; index++) CHECK(test, has_goal(kept[index]));
}

static uint8_t price_goal(uint64_t goal, uint32_t price_ppm) {
    return costs_bench_price(goal, BENCH_PERSON, CREW_CALLER_PERSON, price_ppm);
}

static bool fold_share(uint64_t run, uint64_t goal, uint32_t share_ppm) {
    crew_seat_cost cost = {.run = run, .item = goal, .goal = goal, .account = BENCH_ACCOUNT, .share_ppm = share_ppm,
                           .known = CREW_COST_KNOWN_SHARE};
    return costs_bench_fold_cost(&cost);
}

static void t_the_oldest_goal_without_a_price_leaves(ctest_t *test) {
    CHECK(test, costs_bench_open());
    for (uint64_t goal = 1; goal <= COSTS_GOALS; goal++) CHECK(test, end_goal(goal));
    CHECK(test, end_goal(1));
    CHECK(test, has_goal(2));
    CHECK_EQ_U64(test, price_goal(COSTS_GOALS + 1, 10000), CREW_DONE);
    check_goals(test, 2, (const uint64_t[3]){1, 3, COSTS_GOALS + 1});
    CHECK(test, end_goal(COSTS_GOALS + 2));
    check_goals(test, 3, (const uint64_t[3]){1, 4, COSTS_GOALS + 2});
    CHECK_EQ_U64(test, costs_bench_book()->dropped_goals, 0);
    CHECK(test, costs_bench_folds_again());
}

static void t_goals_with_a_price_or_a_run_stay(ctest_t *test) {
    uint64_t running;
    CHECK(test, costs_bench_open());
    running = start_run(1, CREW_JOB_CODER);
    for (uint64_t goal = 2; goal <= COSTS_GOALS; goal++) CHECK_EQ_U64(test, price_goal(goal, 10000), CREW_DONE);
    CHECK_EQ_U64(test, price_goal(COSTS_GOALS + 1, 10000), CREW_FULL);
    CHECK(test, start_run(COSTS_GOALS + 1, CREW_JOB_CODER) != 0);
    CHECK_EQ_U64(test, costs_bench_book()->dropped_goals, 1);
    CHECK(test, costs_bench_ended(running, BENCH_ACCOUNT, 5));
    CHECK_EQ_U64(test, price_goal(COSTS_GOALS + 1, 10000), CREW_DONE);
    CHECK(test, !has_goal(1));
    CHECK_EQ_U64(test, price_goal(COSTS_GOALS + 2, 10000), CREW_FULL);
    CHECK_EQ_U64(test, price_goal(2, 0), CREW_DONE);
    CHECK_EQ_U64(test, price_goal(COSTS_GOALS + 2, 10000), CREW_DONE);
    CHECK(test, !has_goal(2) && has_goal(3));
    CHECK(test, costs_bench_folds_again());
}

static void t_a_goal_that_left_begins_at_zero(ctest_t *test) {
    uint64_t early;
    uint64_t late;
    CHECK(test, costs_bench_open());
    early = start_run(1, CREW_JOB_CODER);
    CHECK(test, fold_share(early, 1, 700) && costs_bench_ended(early, BENCH_ACCOUNT, 5));
    for (uint64_t goal = 2; goal <= COSTS_GOALS + 1; goal++) CHECK(test, end_goal(goal));
    CHECK(test, !has_goal(1));
    late = start_run(1, CREW_JOB_CODER);
    CHECK(test, fold_share(late, 1, 1000));
    CHECK(test, fold_share(early, 1, 800));
    CHECK_EQ_U64(test, costs_find_goal(costs_bench_book(), 1)->used_ppm, 1000);
    CHECK(test, costs_bench_folds_again());
}

static void fill_talks(uint64_t runs[2]) {
    runs[0] = start_run(BENCH_TALK, CREW_JOB_ANSWERER);
    runs[1] = start_run(BENCH_TALK + 1, CREW_JOB_ANSWERER);
    for (uint64_t talk = 2; talk < COSTS_TALKS; talk++) (void)start_run(BENCH_TALK + talk, CREW_JOB_ANSWERER);
    (void)start_run(BENCH_TALK, CREW_JOB_ANSWERER);
}

static void check_talk_share(ctest_t *test, uint64_t run, uint64_t talk, uint64_t expected) {
    costs_figures_view view;
    CHECK(test, fold_share(run, talk, 300));
    CHECK(test, costs_talk_of(costs_bench_book(), talk, &view));
    CHECK_EQ_U64(test, view.share_ppm, expected);
}

static void t_the_oldest_talk_leaves(ctest_t *test) {
    uint64_t runs[2];
    CHECK(test, costs_bench_open());
    fill_talks(runs);
    CHECK(test, has_talk(BENCH_TALK + 1));
    (void)start_run(BENCH_TALK + COSTS_TALKS, CREW_JOB_ANSWERER);
    CHECK(test, has_talk(BENCH_TALK + COSTS_TALKS));
    CHECK(test, !has_talk(BENCH_TALK + 1));
    CHECK(test, has_talk(BENCH_TALK + 2));
    check_talk_share(test, runs[0], BENCH_TALK, 300);
    (void)start_run(BENCH_TALK + 1, CREW_JOB_ANSWERER);
    check_talk_share(test, runs[1], BENCH_TALK + 1, UINT64_MAX);
    CHECK(test, costs_bench_folds_again());
}

static void t_a_talk_that_left_gets_no_price(ctest_t *test) {
    CHECK(test, costs_bench_open());
    for (uint64_t talk = 0; talk <= COSTS_TALKS; talk++) (void)start_run(BENCH_TALK + talk, CREW_JOB_ANSWERER);
    CHECK(test, !has_talk(BENCH_TALK));
    CHECK_EQ_U64(test, price_goal(BENCH_TALK, 10000), CREW_BAD_VALUE);
    for (uint32_t index = COSTS_TALKS + 1; index < COSTS_RUNS; index++) {
        (void)start_run(BENCH_TALK + COSTS_TALKS, CREW_JOB_ANSWERER);
    }
    CHECK_EQ_U64(test, price_goal(BENCH_TALK, 10000), CREW_BAD_VALUE);
    (void)start_run(BENCH_TALK + COSTS_TALKS, CREW_JOB_ANSWERER);
    CHECK_EQ_U64(test, price_goal(BENCH_TALK, 10000), CREW_DONE);
    CHECK(test, costs_bench_folds_again());
}

static void t_a_kept_talk_without_kept_runs_gets_no_price(ctest_t *test) {
    CHECK(test, costs_bench_open());
    (void)start_run(BENCH_TALK, CREW_JOB_ANSWERER);
    for (uint32_t index = 0; index < COSTS_RUNS; index++) (void)start_run(BENCH_GOAL, CREW_JOB_CODER);
    CHECK_EQ_U64(test, price_goal(BENCH_TALK, 10000), CREW_BAD_VALUE);
    CHECK(test, costs_bench_folds_again());
}

CTEST_SUITE("costs_room",
            {"the_oldest_goal_without_a_price_leaves", t_the_oldest_goal_without_a_price_leaves},
            {"goals_with_a_price_or_a_run_stay", t_goals_with_a_price_or_a_run_stay},
            {"a_goal_that_left_begins_at_zero", t_a_goal_that_left_begins_at_zero},
            {"the_oldest_talk_leaves", t_the_oldest_talk_leaves},
            {"a_talk_that_left_gets_no_price", t_a_talk_that_left_gets_no_price},
            {"a_kept_talk_without_kept_runs_gets_no_price", t_a_kept_talk_without_kept_runs_gets_no_price})
