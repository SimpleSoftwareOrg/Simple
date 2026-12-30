#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/costs/tests/costs_bench.h"

static bool send_amount(uint64_t run, uint64_t answer, uint64_t amount, uint8_t basis) {
    bench_purse_spec spec = {.purse = BENCH_PURSE, .run = run, .answer = answer, .amount = amount, .basis = basis};
    return costs_bench_purse_used(&spec);
}

static uint64_t start_coder_run(void) {
    bench_given_spec given = {.item = BENCH_ITEM, .goal = BENCH_GOAL, .account = BENCH_ACCOUNT,
                              .person = BENCH_PERSON, .job = CREW_JOB_CODER};
    return costs_bench_given(&given);
}

static void check_run_money(ctest_t *test, uint64_t run, uint64_t expected, uint8_t whole) {
    costs_run_view view;
    CHECK(test, costs_run_view_of(costs_bench_book(), run, &view));
    CHECK_EQ_U64(test, view.money_paid, expected);
    CHECK_EQ_U64(test, view.money_whole, whole);
}

static void t_whole_run_replaces_answers_after(ctest_t *test) {
    uint64_t run;
    CHECK(test, costs_bench_open());
    run = start_coder_run();
    CHECK(test, send_amount(run, 1, 300, CREW_AMOUNT_COMPUTED));
    CHECK(test, send_amount(run, 1, 300, CREW_AMOUNT_COMPUTED));
    CHECK(test, send_amount(run, 2, 450, CREW_AMOUNT_TOLD));
    check_run_money(test, run, 750, 0);
    CHECK(test, send_amount(run, CREW_ANSWER_WHOLE_RUN, 600, CREW_AMOUNT_TOLD));
    check_run_money(test, run, 600, 1);
    CHECK(test, send_amount(run, 3, 999, CREW_AMOUNT_COMPUTED));
    check_run_money(test, run, 600, 1);
    CHECK(test, costs_bench_folds_again());
}

static void t_bill_counts_in_asked_month(ctest_t *test) {
    int64_t jan_2026 = INT64_C(1767225600000000);
    int64_t feb_2026 = INT64_C(1769904000000000);
    uint64_t ask_jan;
    uint64_t ask_feb;
    CHECK(test, costs_bench_open());
    CHECK_EQ_U64(test, costs_month_from_us(jan_2026), 202601);
    CHECK_EQ_U64(test, costs_month_from_us(feb_2026), 202602);
    CHECK_EQ_U64(test, costs_month_from_us(0), COSTS_MONTH_UNKNOWN);
    ask_jan = costs_bench_bill_ask(BENCH_PERSON, BENCH_PURSE, 5000, jan_2026);
    ask_feb = costs_bench_bill_ask(BENCH_PERSON, BENCH_PURSE, 7000, feb_2026);
    CHECK(test, ask_jan != 0 && ask_feb != 0);
    CHECK(test, send_amount(0, ask_jan, 5000, CREW_AMOUNT_BILL));
    CHECK(test, send_amount(0, ask_jan, 5000, CREW_AMOUNT_BILL));
    CHECK(test, send_amount(0, ask_feb, 7000, CREW_AMOUNT_BILL));
    CHECK(test, send_amount(0, 99999, 1234, CREW_AMOUNT_BILL));
    CHECK_EQ_U64(test, costs_bill_of(costs_bench_book(), BENCH_PURSE, 202601), 5000);
    CHECK_EQ_U64(test, costs_bill_of(costs_bench_book(), BENCH_PURSE, 202602), 7000);
    CHECK_EQ_U64(test, costs_bill_of(costs_bench_book(), BENCH_PURSE, COSTS_MONTH_UNKNOWN), 1234);
    CHECK_EQ_U64(test, costs_bill_of(costs_bench_book(), BENCH_PURSE, 202603), UINT64_MAX);
    CHECK(test, costs_bench_folds_again());
}

static void check_overflow_clear_emitted(ctest_t *test) {
    crew_seat_cost emitted;
    CHECK_EQ_U64(test, costs_bench_count(CREW_KIND_SEAT_COST), 1);
    CHECK(test, costs_bench_output(CREW_KIND_SEAT_COST, 0, &emitted, sizeof emitted));
    CHECK_EQ_U64(test, emitted.known & CREW_COST_KNOWN_MONEY, 0);
    CHECK_EQ_U64(test, emitted.money_paid, 0);
}

static void check_bad_combinations(ctest_t *test, uint64_t run) {
    CHECK(test, send_amount(run, 1, 100, CREW_AMOUNT_BILL));
    CHECK(test, send_amount(0, 2, 100, CREW_AMOUNT_COMPUTED));
    CHECK(test, send_amount(run, CREW_ANSWER_WHOLE_RUN, 100, CREW_AMOUNT_COMPUTED));
    CHECK(test, send_amount(0, CREW_ANSWER_WHOLE_RUN, 100, CREW_AMOUNT_BILL));
    CHECK_EQ_U64(test, costs_bench_book()->bad_amounts, 4);
    CHECK_EQ_U64(test, costs_bill_of(costs_bench_book(), BENCH_PURSE, COSTS_MONTH_UNKNOWN), UINT64_MAX);
}

static void t_bad_amounts_and_overflow_refused(ctest_t *test) {
    costs_run_view view;
    uint64_t run;
    uint64_t large = (uint64_t)INT64_MAX - 10;
    CHECK(test, costs_bench_open());
    run = start_coder_run();
    check_bad_combinations(test, run);
    CHECK(test, costs_bench_ended(run, BENCH_ACCOUNT, 100));
    CHECK(test, send_amount(run, 3, large, CREW_AMOUNT_COMPUTED));
    CHECK_EQ_U64(test, costs_bench_count(CREW_KIND_SEAT_COST), 1);
    CHECK(test, send_amount(run, 4, 20, CREW_AMOUNT_COMPUTED));
    check_overflow_clear_emitted(test);
    CHECK_EQ_U64(test, costs_bench_book()->bad_amounts, 5);
    CHECK(test, costs_run_view_of(costs_bench_book(), run, &view));
    CHECK_EQ_U64(test, view.money_paid, UINT64_MAX);
    CHECK_EQ_U64(test, view.known & CREW_COST_KNOWN_MONEY, 0);
    CHECK(test, costs_bench_folds_again());
}

static void t_duplicate_whole_run_ignored(ctest_t *test) {
    bench_purse_spec other = {.purse = BENCH_PURSE + 1, .run = 0, .answer = CREW_ANSWER_WHOLE_RUN,
                              .amount = 888, .basis = CREW_AMOUNT_TOLD};
    uint64_t run;
    CHECK(test, costs_bench_open());
    run = start_coder_run();
    other.run = run;
    CHECK(test, send_amount(run, CREW_ANSWER_WHOLE_RUN, 600, CREW_AMOUNT_TOLD));
    CHECK(test, send_amount(run, CREW_ANSWER_WHOLE_RUN, 999, CREW_AMOUNT_TOLD));
    CHECK_EQ_U64(test, costs_bench_count(CREW_KIND_SEAT_COST), 0);
    CHECK(test, costs_bench_purse_used(&other));
    CHECK_EQ_U64(test, costs_bench_count(CREW_KIND_SEAT_COST), 0);
    check_run_money(test, run, 600, 1);
    CHECK(test, costs_bench_folds_again());
}

static void t_a_bill_total_above_the_limit_is_unknown(ctest_t *test) {
    CHECK(test, costs_bench_open());
    CHECK(test, send_amount(0, 1, (uint64_t)INT64_MAX - 1, CREW_AMOUNT_BILL));
    CHECK(test, send_amount(0, 2, 1, CREW_AMOUNT_BILL));
    CHECK_EQ_U64(test, costs_bill_of(costs_bench_book(), BENCH_PURSE, COSTS_MONTH_UNKNOWN), (uint64_t)INT64_MAX);
    CHECK(test, send_amount(0, 3, 1, CREW_AMOUNT_BILL));
    CHECK_EQ_U64(test, costs_bill_of(costs_bench_book(), BENCH_PURSE, COSTS_MONTH_UNKNOWN), UINT64_MAX);
    CHECK_EQ_U64(test, costs_bench_book()->bad_amounts, 1);
    CHECK(test, costs_bench_folds_again());
}

static void t_no_row_before_the_end(ctest_t *test) {
    crew_seat_cost emitted;
    uint64_t run;
    CHECK(test, costs_bench_open());
    run = start_coder_run();
    CHECK(test, send_amount(run, 1, 300, CREW_AMOUNT_COMPUTED));
    CHECK_EQ_U64(test, costs_bench_count(CREW_KIND_SEAT_COST), 0);
    CHECK(test, send_amount(run, 2, 200, CREW_AMOUNT_COMPUTED));
    CHECK_EQ_U64(test, costs_bench_count(CREW_KIND_SEAT_COST), 0);
    CHECK(test, costs_bench_ended(run, BENCH_ACCOUNT, 5));
    CHECK_EQ_U64(test, costs_bench_count(CREW_KIND_SEAT_COST), 1);
    CHECK(test, costs_bench_output(CREW_KIND_SEAT_COST, 0, &emitted, sizeof emitted));
    CHECK_EQ_U64(test, emitted.money_paid, 500);
    CHECK(test, costs_bench_ended(run, BENCH_ACCOUNT, 5));
    CHECK_EQ_U64(test, costs_bench_count(CREW_KIND_SEAT_COST), 0);
    CHECK(test, costs_bench_folds_again());
}

CTEST_SUITE("costs_money",
            {"whole_run_replaces_answers_after", t_whole_run_replaces_answers_after},
            {"bill_counts_in_asked_month", t_bill_counts_in_asked_month},
            {"bad_amounts_and_overflow_refused", t_bad_amounts_and_overflow_refused},
            {"duplicate_whole_run_ignored", t_duplicate_whole_run_ignored},
            {"a_bill_total_above_the_limit_is_unknown", t_a_bill_total_above_the_limit_is_unknown},
            {"no_row_before_the_end", t_no_row_before_the_end})
