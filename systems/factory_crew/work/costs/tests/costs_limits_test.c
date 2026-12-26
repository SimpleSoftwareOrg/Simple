#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/costs/tests/costs_bench.h"

static uint64_t start_talk_run(uint64_t talk, uint64_t person) {
    bench_given_spec given = {.item = talk, .goal = talk, .account = BENCH_ACCOUNT,
                              .person = person, .job = CREW_JOB_ANSWERER};
    return costs_bench_given(&given);
}

static bool send_week_limit(uint64_t account) {
    bench_limit_spec spec = {.account = account, .window = CREW_WINDOW_WEEK, .used_ppm = 1000,
                             .known = CREW_LIMIT_KNOWN_USED};
    return costs_bench_limit(&spec);
}

static bool send_bill(uint64_t answer) {
    bench_purse_spec spec = {.purse = BENCH_PURSE, .run = 0, .answer = answer, .amount = 100,
                             .basis = CREW_AMOUNT_BILL};
    return costs_bench_purse_used(&spec);
}

static void t_talk_answers_by_person_day_and_talk(ctest_t *test) {
    crew_seat_cost cost;
    costs_figures_view day_view;
    costs_figures_view talk_view;
    uint32_t day;
    uint64_t run;
    CHECK(test, costs_bench_open());
    day = costs_day_from_us(costs_bench_now());
    run = start_talk_run(BENCH_TALK, BENCH_PERSON);
    CHECK_EQ_U64(test, costs_bench_price(BENCH_TALK, BENCH_PERSON, CREW_CALLER_PERSON, 10000), CREW_BAD_VALUE);
    cost = (crew_seat_cost){.run = run, .item = BENCH_TALK, .goal = BENCH_TALK, .account = BENCH_ACCOUNT,
                            .fresh_tokens = 100, .out_tokens = 50, .list_price = 700, .money_paid = 600,
                            .share_ppm = 1000, .known = CREW_COST_KNOWN_ALL};
    CHECK(test, costs_bench_fold_cost(&cost));
    CHECK(test, costs_person_day_of(costs_bench_book(), BENCH_PERSON, day, &day_view));
    CHECK(test, costs_talk_of(costs_bench_book(), BENCH_TALK, &talk_view));
    CHECK_EQ_U64(test, day_view.tokens.fresh, 100);
    CHECK_EQ_U64(test, day_view.list_price, 700);
    CHECK_EQ_U64(test, day_view.money_paid, 600);
    CHECK_EQ_U64(test, talk_view.share_ppm, 1000);
    cost.share_ppm = 1200;
    CHECK(test, costs_bench_fold_cost(&cost));
    CHECK(test, costs_talk_of(costs_bench_book(), BENCH_TALK, &talk_view));
    CHECK_EQ_U64(test, talk_view.share_ppm, 1200);
    CHECK(test, costs_bench_folds_again());
}

static void t_goals_and_runs_limits(ctest_t *test) {
    bench_given_spec given = {.item = BENCH_ITEM, .goal = 1, .account = BENCH_ACCOUNT,
                              .person = BENCH_PERSON, .job = CREW_JOB_CODER};
    uint64_t first_run = 0;
    CHECK(test, costs_bench_open());
    for (uint64_t goal = 1; goal <= COSTS_GOALS; goal++) {
        CHECK_EQ_U64(test, costs_bench_price(goal, BENCH_PERSON, CREW_CALLER_PERSON, 10000), CREW_DONE);
    }
    CHECK_EQ_U64(test, costs_bench_price(COSTS_GOALS + 1, BENCH_PERSON, CREW_CALLER_PERSON, 10000), CREW_FULL);
    for (uint32_t index = 0; index < COSTS_RUNS; index++) {
        uint64_t run = costs_bench_given(&given);
        if (index == 0) first_run = run;
    }
    CHECK(test, costs_find_run(costs_bench_book(), first_run) != NULL);
    (void)costs_bench_given(&given);
    CHECK(test, costs_find_run(costs_bench_book(), first_run) == NULL);
    CHECK(test, costs_bench_folds_again());
}

static void t_persons_and_days_limits(ctest_t *test) {
    costs_figures_view view;
    uint32_t first_day;
    CHECK(test, costs_bench_open());
    first_day = costs_day_from_us(costs_bench_now());
    for (uint64_t person = 1; person <= COSTS_PERSONS; person++) {
        (void)start_talk_run(BENCH_TALK + person, person);
    }
    CHECK_EQ_U64(test, costs_bench_book()->dropped_persons, 0);
    (void)start_talk_run(BENCH_TALK + 99, COSTS_PERSONS + 1);
    CHECK_EQ_U64(test, costs_bench_book()->dropped_persons, 1);
    for (uint32_t day = 0; day < COSTS_DAYS; day++) {
        costs_bench_set_time(BENCH_START_US + (int64_t)day * BENCH_DAY_US);
        (void)start_talk_run(BENCH_TALK + 1, 1);
    }
    CHECK(test, costs_person_day_of(costs_bench_book(), 1, first_day, &view));
    costs_bench_set_time(BENCH_START_US + (int64_t)COSTS_DAYS * BENCH_DAY_US);
    (void)start_talk_run(BENCH_TALK + 1, 1);
    CHECK(test, !costs_person_day_of(costs_bench_book(), 1, first_day, &view));
    CHECK(test, costs_bench_folds_again());
}

static void check_oldest_bill_leaves(ctest_t *test) {
    int64_t next_us = INT64_C(1767225600000000) + (int64_t)COSTS_BILLS * 32 * BENCH_DAY_US;
    uint64_t ask = costs_bench_bill_ask(1, BENCH_PURSE, 100, next_us);
    CHECK(test, send_bill(ask));
    CHECK_EQ_U64(test, costs_bill_of(costs_bench_book(), BENCH_PURSE, costs_month_from_us(next_us)), 100);
    CHECK_EQ_U64(test, costs_bill_of(costs_bench_book(), BENCH_PURSE, 202601), UINT64_MAX);
    CHECK_EQ_U64(test, costs_bill_of(costs_bench_book(), BENCH_PURSE, 202602), 100);
    CHECK_EQ_U64(test, costs_bench_book()->dropped_bills, 1);
}

static void t_windows_and_bills_limits(ctest_t *test) {
    CHECK(test, costs_bench_open());
    for (uint64_t account = 1; account <= COSTS_WINDOWS; account++) {
        CHECK(test, send_week_limit(account));
    }
    CHECK_EQ_U64(test, costs_bench_book()->dropped_windows, 0);
    CHECK(test, send_week_limit(COSTS_WINDOWS + 1));
    CHECK_EQ_U64(test, costs_bench_book()->dropped_windows, 1);
    for (uint32_t index = 0; index < COSTS_BILLS; index++) {
        int64_t month_us = INT64_C(1767225600000000) + (int64_t)index * 32 * BENCH_DAY_US;
        uint64_t ask = costs_bench_bill_ask(1, BENCH_PURSE, 100, month_us);
        CHECK(test, send_bill(ask));
    }
    CHECK_EQ_U64(test, costs_bench_book()->dropped_bills, 0);
    CHECK(test, send_bill(999999));
    CHECK_EQ_U64(test, costs_bench_book()->dropped_bills, 1);
    CHECK_EQ_U64(test, costs_bill_of(costs_bench_book(), BENCH_PURSE, 202601), 100);
    check_oldest_bill_leaves(test);
    CHECK(test, costs_bench_folds_again());
}

static void t_late_cost_skips_evicted_day(ctest_t *test) {
    costs_figures_view view;
    crew_seat_cost cost;
    uint32_t day_zero;
    uint32_t day_one;
    uint64_t first_run;
    CHECK(test, costs_bench_open());
    day_zero = costs_day_from_us(BENCH_START_US);
    day_one = costs_day_from_us(BENCH_START_US + BENCH_DAY_US);
    first_run = start_talk_run(BENCH_TALK, 1);
    for (uint32_t day = 1; day <= COSTS_DAYS; day++) {
        costs_bench_set_time(BENCH_START_US + (int64_t)day * BENCH_DAY_US);
        (void)start_talk_run(BENCH_TALK, 1);
    }
    CHECK(test, !costs_person_day_of(costs_bench_book(), 1, day_zero, &view));
    CHECK(test, costs_person_day_of(costs_bench_book(), 1, day_one, &view));
    cost = (crew_seat_cost){.run = first_run, .item = BENCH_TALK, .goal = BENCH_TALK, .account = BENCH_ACCOUNT,
                            .fresh_tokens = 10, .list_price = 50, .money_paid = 40, .share_ppm = 100,
                            .known = CREW_COST_KNOWN_ALL};
    CHECK(test, costs_bench_fold_cost(&cost));
    CHECK(test, !costs_person_day_of(costs_bench_book(), 1, day_zero, &view));
    CHECK(test, costs_person_day_of(costs_bench_book(), 1, day_one, &view));
    CHECK(test, costs_bench_folds_again());
}

static bool send_single_answer(uint64_t run, uint64_t answer) {
    bench_purse_spec spec = {.purse = BENCH_PURSE, .run = run, .answer = answer, .amount = 1,
                             .basis = CREW_AMOUNT_COMPUTED};
    return costs_bench_purse_used(&spec);
}

static void t_bill_asks_limits(ctest_t *test) {
    int64_t jan_2026 = INT64_C(1767225600000000);
    int64_t feb_2026 = INT64_C(1769904000000000);
    uint64_t first_ask = 0;
    uint64_t last_ask = 0;
    CHECK(test, costs_bench_open());
    for (uint32_t index = 0; index < COSTS_BILL_ASKS; index++) {
        uint64_t ask = costs_bench_bill_ask(1, BENCH_PURSE, 100, jan_2026);
        if (index == 0) first_ask = ask;
    }
    last_ask = costs_bench_bill_ask(1, BENCH_PURSE, 100, feb_2026);
    CHECK(test, send_bill(first_ask) && send_bill(last_ask));
    CHECK_EQ_U64(test, costs_bill_of(costs_bench_book(), BENCH_PURSE, COSTS_MONTH_UNKNOWN), 100);
    CHECK_EQ_U64(test, costs_bill_of(costs_bench_book(), BENCH_PURSE, 202602), 100);
    CHECK(test, costs_bench_folds_again());
}

static void t_seen_answers_limits(ctest_t *test) {
    bench_given_spec given = {.item = BENCH_ITEM, .goal = BENCH_GOAL, .account = BENCH_ACCOUNT,
                              .person = BENCH_PERSON, .job = CREW_JOB_CODER};
    costs_run_view view;
    uint64_t run;
    CHECK(test, costs_bench_open());
    run = costs_bench_given(&given);
    for (uint64_t answer = 1; answer <= COSTS_ANSWERS_SEEN; answer++) {
        CHECK(test, send_single_answer(run, answer));
    }
    CHECK(test, send_single_answer(run, COSTS_ANSWERS_SEEN));
    CHECK(test, costs_run_view_of(costs_bench_book(), run, &view));
    CHECK_EQ_U64(test, view.money_paid, COSTS_ANSWERS_SEEN);
    CHECK(test, send_single_answer(run, COSTS_ANSWERS_SEEN + 1));
    CHECK(test, send_single_answer(run, 1));
    CHECK(test, costs_run_view_of(costs_bench_book(), run, &view));
    CHECK_EQ_U64(test, view.money_paid, COSTS_ANSWERS_SEEN + 2);
    CHECK(test, costs_bench_folds_again());
}

static bool fold_talk_amounts(uint64_t run, uint64_t value) {
    crew_seat_cost cost = {.run = run, .item = BENCH_TALK, .goal = BENCH_TALK, .account = BENCH_ACCOUNT,
                           .fresh_tokens = value, .list_price = value, .money_paid = value,
                           .known = CREW_COST_KNOWN_TOKENS | CREW_COST_KNOWN_PRICE | CREW_COST_KNOWN_MONEY};
    return costs_bench_fold_cost(&cost);
}

static void check_wide_overflow(ctest_t *test, const costs_figures_view *view) {
    CHECK_EQ_U64(test, view->tokens.fresh, UINT64_MAX);
    CHECK_EQ_U64(test, view->known & CREW_COST_KNOWN_TOKENS, 0);
    CHECK_EQ_U64(test, view->tokens.ended_total, UINT64_MAX);
    CHECK_EQ_U64(test, view->ended_tokens_known, 0);
    CHECK_EQ_U64(test, view->list_price, UINT64_MAX);
    CHECK_EQ_U64(test, view->known & CREW_COST_KNOWN_PRICE, 0);
    CHECK_EQ_U64(test, view->money_paid, UINT64_MAX);
    CHECK_EQ_U64(test, view->known & CREW_COST_KNOWN_MONEY, 0);
}

static void check_wide_exact(ctest_t *test, const costs_figures_view *view, uint64_t expected) {
    CHECK_EQ_U64(test, view->tokens.fresh, expected);
    CHECK(test, (view->known & CREW_COST_KNOWN_TOKENS) != 0);
    CHECK_EQ_U64(test, view->list_price, expected);
    CHECK(test, (view->known & CREW_COST_KNOWN_PRICE) != 0);
    CHECK_EQ_U64(test, view->money_paid, expected);
    CHECK(test, (view->known & CREW_COST_KNOWN_MONEY) != 0);
}

static void check_ended_totals(ctest_t *test, uint32_t day, uint64_t expected) {
    costs_figures_view view;
    CHECK(test, costs_talk_of(costs_bench_book(), BENCH_TALK, &view));
    CHECK_EQ_U64(test, view.tokens.ended_total, expected);
    CHECK_EQ_U64(test, view.ended_tokens_known, expected != UINT64_MAX);
    CHECK(test, costs_person_day_of(costs_bench_book(), BENCH_PERSON, day, &view));
    CHECK_EQ_U64(test, view.tokens.ended_total, expected);
    CHECK_EQ_U64(test, view.ended_tokens_known, expected != UINT64_MAX);
}

static void t_ended_totals_are_exact_to_the_limit(ctest_t *test) {
    uint64_t largest = (uint64_t)INT64_MAX;
    uint64_t run;
    uint32_t day;
    CHECK(test, costs_bench_open());
    day = costs_day_from_us(costs_bench_now());
    run = start_talk_run(BENCH_TALK, BENCH_PERSON);
    CHECK(test, costs_bench_ended(run, BENCH_ACCOUNT, largest));
    CHECK_EQ_U64(test, costs_find_run(costs_bench_book(), run)->figures.tokens.ended_total, largest);
    check_ended_totals(test, day, largest);
    CHECK(test, costs_bench_ended(start_talk_run(BENCH_TALK, BENCH_PERSON), BENCH_ACCOUNT, largest - 1));
    check_ended_totals(test, day, 2 * largest - 1);
    CHECK(test, costs_bench_ended(start_talk_run(BENCH_TALK, BENCH_PERSON), BENCH_ACCOUNT, 3));
    check_ended_totals(test, day, UINT64_MAX);
    CHECK(test, costs_bench_folds_again());
}

static void seed_three_talk_runs(ctest_t *test, uint64_t runs[3], uint64_t value) {
    for (uint32_t index = 0; index < 3; index++) {
        runs[index] = start_talk_run(BENCH_TALK, BENCH_PERSON);
        CHECK(test, runs[index] != 0);
        CHECK(test, fold_talk_amounts(runs[index], value));
        CHECK(test, costs_bench_ended(runs[index], BENCH_ACCOUNT, value));
    }
}

static void t_talk_large_totals_replace_without_loss(ctest_t *test) {
    uint64_t runs[3];
    uint32_t day;
    costs_figures_view talk_view;
    costs_figures_view day_view;
    CHECK(test, costs_bench_open());
    day = costs_day_from_us(costs_bench_now());
    seed_three_talk_runs(test, runs, (uint64_t)INT64_MAX);
    CHECK(test, costs_talk_of(costs_bench_book(), BENCH_TALK, &talk_view));
    CHECK(test, costs_person_day_of(costs_bench_book(), BENCH_PERSON, day, &day_view));
    check_wide_overflow(test, &talk_view);
    check_wide_overflow(test, &day_view);
    CHECK(test, fold_talk_amounts(runs[2], 0));
    CHECK(test, costs_talk_of(costs_bench_book(), BENCH_TALK, &talk_view));
    CHECK(test, costs_person_day_of(costs_bench_book(), BENCH_PERSON, day, &day_view));
    check_wide_exact(test, &talk_view, UINT64_MAX - 1);
    check_wide_exact(test, &day_view, UINT64_MAX - 1);
    CHECK(test, costs_bench_folds_again());
}

CTEST_SUITE("costs_limits",
            {"talk_answers_by_person_day_and_talk", t_talk_answers_by_person_day_and_talk},
            {"goals_and_runs_limits", t_goals_and_runs_limits},
            {"persons_and_days_limits", t_persons_and_days_limits},
            {"windows_and_bills_limits", t_windows_and_bills_limits},
            {"late_cost_skips_evicted_day", t_late_cost_skips_evicted_day},
            {"bill_asks_limits", t_bill_asks_limits},
            {"seen_answers_limits", t_seen_answers_limits},
            {"talk_large_totals_replace_without_loss", t_talk_large_totals_replace_without_loss},
            {"ended_totals_are_exact_to_the_limit", t_ended_totals_are_exact_to_the_limit})
