#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/costs/tests/costs_bench.h"

static bool end_with_share(uint64_t item, uint32_t share_ppm, uint64_t tokens) {
    bench_given_spec given = {.item = item, .goal = BENCH_GOAL, .account = BENCH_ACCOUNT,
                              .person = BENCH_PERSON, .job = CREW_JOB_CODER};
    uint64_t run = costs_bench_given(&given);
    crew_seat_cost cost = {.run = run, .item = item, .goal = BENCH_GOAL, .account = BENCH_ACCOUNT,
                           .list_price = 100000, .share_ppm = share_ppm,
                           .known = CREW_COST_KNOWN_PRICE | CREW_COST_KNOWN_SHARE};
    return run != 0 && costs_bench_fold_cost(&cost) && costs_bench_ended(run, BENCH_ACCOUNT, tokens);
}

static void t_at_one_and_a_half_times_the_price_it_waits(ctest_t *test) {
    crew_goal_over over;
    CHECK(test, costs_bench_open());
    CHECK_EQ_U64(test, costs_bench_price(BENCH_GOAL, BENCH_PERSON, CREW_CALLER_PROGRAM, 10 * BENCH_POINT), CREW_DONE);
    CHECK(test, end_with_share(BENCH_ITEM, 149000, 100));
    CHECK(test, !costs_goal_waits(costs_bench_book(), BENCH_GOAL));
    CHECK_EQ_U64(test, costs_bench_count(CREW_KIND_GOAL_OVER), 0);
    CHECK(test, end_with_share(BENCH_ITEM + 1, 1000, 10));
    CHECK(test, costs_goal_waits(costs_bench_book(), BENCH_GOAL));
    CHECK_EQ_U64(test, costs_bench_count(CREW_KIND_GOAL_OVER), 1);
    CHECK(test, costs_bench_output(CREW_KIND_GOAL_OVER, 0, &over, sizeof over));
    CHECK_EQ_U64(test, over.used_ppm, 150000);
    CHECK_EQ_U64(test, over.price_ppm, 10 * BENCH_POINT);
    CHECK(test, end_with_share(BENCH_ITEM + 2, 50000, 50));
    CHECK(test, costs_goal_waits(costs_bench_book(), BENCH_GOAL));
    CHECK_EQ_U64(test, costs_bench_count(CREW_KIND_GOAL_OVER), 0);
    CHECK(test, costs_bench_folds_again());
}

static void t_person_lifts_wait_and_program_cannot(ctest_t *test) {
    CHECK(test, costs_bench_open());
    CHECK_EQ_U64(test, costs_bench_price(BENCH_GOAL, BENCH_PERSON, CREW_CALLER_PERSON, 10000), CREW_DONE);
    CHECK(test, end_with_share(BENCH_ITEM, 15000, 200));
    CHECK(test, costs_goal_waits(costs_bench_book(), BENCH_GOAL));
    CHECK_EQ_U64(test, costs_bench_price(BENCH_GOAL, BENCH_PERSON, CREW_CALLER_PROGRAM, 50000), CREW_NOT_AGREED);
    CHECK(test, costs_goal_waits(costs_bench_book(), BENCH_GOAL));
    CHECK_EQ_U64(test, costs_bench_price(BENCH_GOAL, BENCH_PERSON, CREW_CALLER_PERSON, 10000), CREW_DONE);
    CHECK(test, costs_goal_waits(costs_bench_book(), BENCH_GOAL));
    CHECK_EQ_U64(test, costs_bench_price(BENCH_GOAL, BENCH_PERSON, CREW_CALLER_PERSON, 20000), CREW_DONE);
    CHECK(test, !costs_goal_waits(costs_bench_book(), BENCH_GOAL));
    CHECK_EQ_U64(test, costs_bench_price(BENCH_GOAL, BENCH_PERSON, CREW_CALLER_PERSON, 0), CREW_DONE);
    CHECK_EQ_U64(test, costs_find_goal(costs_bench_book(), BENCH_GOAL)->priced, 0);
    CHECK(test, costs_bench_folds_again());
}

static void t_odd_price_boundary_and_bad_requests(ctest_t *test) {
    bench_given_spec given = {.item = BENCH_ITEM, .goal = BENCH_GOAL, .account = BENCH_ACCOUNT,
                              .person = BENCH_PERSON, .job = CREW_JOB_CODER};
    uint64_t run;
    crew_seat_cost cost;
    CHECK(test, costs_bench_open());
    CHECK_EQ_U64(test, costs_bench_price(0, BENCH_PERSON, CREW_CALLER_PERSON, 1000), CREW_BAD_VALUE);
    CHECK_EQ_U64(test, costs_bench_price(BENCH_GOAL, BENCH_PERSON, CREW_CALLER_PERSON, (uint64_t)UINT32_MAX + 1),
                 CREW_BAD_VALUE);
    CHECK_EQ_U64(test, costs_bench_price(BENCH_GOAL, BENCH_PERSON, CREW_CALLER_PERSON, 3), CREW_DONE);
    run = costs_bench_given(&given);
    cost = (crew_seat_cost){.run = run, .item = BENCH_ITEM, .goal = BENCH_GOAL, .account = BENCH_ACCOUNT,
                            .list_price = 100000, .share_ppm = 4,
                            .known = CREW_COST_KNOWN_PRICE | CREW_COST_KNOWN_SHARE};
    CHECK(test, costs_bench_fold_cost(&cost) && costs_bench_ended(run, BENCH_ACCOUNT, 10));
    CHECK(test, !costs_goal_waits(costs_bench_book(), BENCH_GOAL));
    CHECK(test, end_with_share(BENCH_ITEM + 1, 1, 10));
    CHECK(test, costs_goal_waits(costs_bench_book(), BENCH_GOAL));
    CHECK_EQ_U64(test, costs_bench_count(CREW_KIND_GOAL_OVER), 1);
    CHECK(test, costs_bench_folds_again());
}

static bool end_goal_share(uint64_t goal, uint64_t item, uint32_t share_ppm, uint64_t tokens) {
    bench_given_spec given = {.item = item, .goal = goal, .account = BENCH_ACCOUNT,
                              .person = BENCH_PERSON, .job = CREW_JOB_CODER};
    uint64_t run = costs_bench_given(&given);
    crew_seat_cost cost = {.run = run, .item = item, .goal = goal, .account = BENCH_ACCOUNT,
                           .list_price = 100000, .share_ppm = share_ppm,
                           .known = CREW_COST_KNOWN_PRICE | CREW_COST_KNOWN_SHARE};
    return run != 0 && costs_bench_fold_cost(&cost) && costs_bench_ended(run, BENCH_ACCOUNT, tokens);
}

static void t_pricing_already_over_waits(ctest_t *test) {
    crew_goal_over over;
    CHECK(test, costs_bench_open());
    CHECK(test, end_goal_share(BENCH_GOAL, BENCH_ITEM, 150000, 100));
    CHECK_EQ_U64(test, costs_bench_price(BENCH_GOAL, BENCH_PERSON, CREW_CALLER_PERSON, 100000), CREW_DONE);
    CHECK(test, costs_goal_waits(costs_bench_book(), BENCH_GOAL));
    CHECK_EQ_U64(test, costs_bench_count(CREW_KIND_GOAL_OVER), 1);
    CHECK(test, costs_bench_output(CREW_KIND_GOAL_OVER, 0, &over, sizeof over));
    CHECK_EQ_U64(test, over.used_ppm, 150000);
    CHECK_EQ_U64(test, over.price_ppm, 100000);
    CHECK_EQ_U64(test, costs_bench_price(BENCH_GOAL, BENCH_PERSON, CREW_CALLER_PERSON, 100000), CREW_DONE);
    CHECK_EQ_U64(test, costs_bench_count(CREW_KIND_GOAL_OVER), 0);
    CHECK_EQ_U64(test, costs_bench_price(BENCH_GOAL + 1, BENCH_PERSON, CREW_CALLER_PERSON, 200000), CREW_DONE);
    CHECK(test, end_goal_share(BENCH_GOAL + 1, BENCH_ITEM + 1, 150000, 100));
    CHECK(test, !costs_goal_waits(costs_bench_book(), BENCH_GOAL + 1));
    CHECK_EQ_U64(test, costs_bench_price(BENCH_GOAL + 1, BENCH_PERSON, CREW_CALLER_PERSON, 100000), CREW_DONE);
    CHECK(test, costs_goal_waits(costs_bench_book(), BENCH_GOAL + 1));
    CHECK_EQ_U64(test, costs_bench_count(CREW_KIND_GOAL_OVER), 1);
    CHECK(test, costs_bench_folds_again());
}

static void t_running_seat_finishes_after_over(ctest_t *test) {
    bench_given_spec given = {.item = BENCH_ITEM + 10, .goal = BENCH_GOAL, .account = BENCH_ACCOUNT,
                              .person = BENCH_PERSON, .job = CREW_JOB_CODER};
    crew_seat_cost cost;
    costs_run_view view;
    uint64_t running;
    CHECK(test, costs_bench_open());
    CHECK_EQ_U64(test, costs_bench_price(BENCH_GOAL, BENCH_PERSON, CREW_CALLER_PROGRAM, 10 * BENCH_POINT), CREW_DONE);
    running = costs_bench_given(&given);
    CHECK(test, running != 0);
    CHECK(test, end_with_share(BENCH_ITEM, 150000, 100));
    CHECK(test, costs_goal_waits(costs_bench_book(), BENCH_GOAL));
    CHECK_EQ_U64(test, costs_bench_count(CREW_KIND_GOAL_OVER), 1);
    cost = (crew_seat_cost){.run = running, .item = BENCH_ITEM + 10, .goal = BENCH_GOAL, .account = BENCH_ACCOUNT,
                            .list_price = 100000, .share_ppm = 25000,
                            .known = CREW_COST_KNOWN_PRICE | CREW_COST_KNOWN_SHARE};
    CHECK(test, costs_bench_fold_cost(&cost));
    CHECK(test, costs_bench_ended(running, BENCH_ACCOUNT, 777));
    CHECK(test, costs_run_view_of(costs_bench_book(), running, &view));
    CHECK_EQ_U64(test, view.ended, 1);
    CHECK_EQ_U64(test, view.tokens.ended_total, 777);
    CHECK_EQ_U64(test, view.share_ppm, 25000);
    CHECK_EQ_U64(test, costs_find_goal(costs_bench_book(), BENCH_GOAL)->used_ppm, 175000);
    CHECK(test, costs_goal_waits(costs_bench_book(), BENCH_GOAL));
    CHECK_EQ_U64(test, costs_bench_count(CREW_KIND_GOAL_OVER), 0);
    CHECK(test, costs_bench_folds_again());
}

static bool week_at(uint32_t used_ppm) {
    bench_limit_spec spec = {.account = BENCH_ACCOUNT, .window = CREW_WINDOW_WEEK, .used_ppm = used_ppm,
                             .known = CREW_LIMIT_KNOWN_USED};
    return costs_bench_limit(&spec);
}

static bool end_priced(uint64_t item) {
    bench_given_spec given = {.item = item, .goal = BENCH_GOAL, .account = BENCH_ACCOUNT,
                              .person = BENCH_PERSON, .job = CREW_JOB_CODER};
    uint64_t run = costs_bench_given(&given);
    crew_seat_cost cost = {.run = run, .item = item, .goal = BENCH_GOAL, .account = BENCH_ACCOUNT,
                           .list_price = 1000, .known = CREW_COST_KNOWN_PRICE};
    return costs_bench_fold_cost(&cost) && costs_bench_ended(run, BENCH_ACCOUNT, 1);
}

static void check_step(ctest_t *test, uint64_t item, uint32_t used_ppm, uint32_t overs) {
    CHECK(test, end_priced(item));
    CHECK(test, week_at(used_ppm));
    CHECK_EQ_U64(test, costs_bench_count(CREW_KIND_GOAL_OVER), overs);
    CHECK(test, costs_goal_waits(costs_bench_book(), BENCH_GOAL) == (used_ppm >= 150000));
}

static void t_the_meter_brings_the_goal_over(ctest_t *test) {
    CHECK(test, costs_bench_open() && week_at(0));
    CHECK_EQ_U64(test, costs_bench_price(BENCH_GOAL, BENCH_PERSON, CREW_CALLER_PERSON, 100000), CREW_DONE);
    check_step(test, 1, 149000, 0);
    check_step(test, 2, 150000, 1);
    check_step(test, 3, 180000, 0);
    CHECK(test, costs_bench_folds_again());
}

CTEST_SUITE("costs_goal",
            {"at_one_and_a_half_times_the_price_it_waits", t_at_one_and_a_half_times_the_price_it_waits},
            {"person_lifts_wait_and_program_cannot", t_person_lifts_wait_and_program_cannot},
            {"odd_price_boundary_and_bad_requests", t_odd_price_boundary_and_bad_requests},
            {"pricing_already_over_waits", t_pricing_already_over_waits},
            {"running_seat_finishes_after_over", t_running_seat_finishes_after_over},
            {"the_meter_brings_the_goal_over", t_the_meter_brings_the_goal_over})
