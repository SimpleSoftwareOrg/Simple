#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/marks/tests/marks_bench.h"

static void t_landed_then_taken_back(ctest_t *test) {
    marks_key key = marks_bench_key(CREW_JOB_CODER, CREW_PLAIN, "alpha");
    uint64_t run;
    scorebook_sums sums;
    crew_work_judged landed = {.item = 10, .judge = CREW_JUDGE_LANDING, .result = CREW_LANDED};
    crew_work_judged undone = {.item = 10, .judge = CREW_JUDGE_RELEASE, .result = CREW_UNDONE};
    CHECK(test, marks_bench_open());
    run = marks_bench_give_seat(10, CREW_JOB_CODER, CREW_PLAIN, "alpha");
    landed.run = run;
    undone.run = run;
    CHECK(test, marks_bench_judge(&landed));
    marks_bench_pass_days(7);
    CHECK(test, marks_bench_judge(&undone));
    marks_bench_pass_days(10);
    sums = marks_sum(marks_bench_book(), &key, marks_bench_now());
    CHECK_EQ_U64(test, sums.pieces, 1);
    CHECK_EQ_U64(test, sums.accepted, 0);
    CHECK_EQ_U64(test, sums.open, 0);
    CHECK(test, marks_bench_folds_again());
}

static void t_taken_back_after_many_other_seats(ctest_t *test) {
    marks_key key = marks_bench_key(CREW_JOB_CODER, CREW_HARD, "slow");
    uint32_t others = 0;
    uint64_t run;
    CHECK(test, marks_bench_open());
    run = marks_bench_give_seat(5, CREW_JOB_CODER, CREW_HARD, "slow");
    CHECK(test, marks_bench_judge(&(crew_work_judged){.run = run, .item = 5, .judge = CREW_JUDGE_LANDING,
                                                      .result = CREW_LANDED}));
    for (uint64_t idx = 0; idx < MARKS_RUNS_MOST + 100u; idx++) {
        others += marks_bench_give_seat(1000 + idx, CREW_JOB_CODER, CREW_PLAIN, "busy") != 0 ? 1u : 0u;
    }
    CHECK_EQ_U64(test, others, MARKS_RUNS_MOST + 100u);
    marks_bench_pass_days(7);
    CHECK(test, marks_bench_judge(&(crew_work_judged){.run = run, .item = 5, .judge = CREW_JUDGE_RELEASE,
                                                      .result = CREW_UNDONE}));
    marks_bench_pass_days(10);
    CHECK_EQ_U64(test, marks_bench_book()->unknown_runs, 0);
    CHECK_EQ_U64(test, marks_sum(marks_bench_book(), &key, marks_bench_now()).pieces, 1);
    CHECK_EQ_U64(test, marks_sum(marks_bench_book(), &key, marks_bench_now()).accepted, 0);
    CHECK(test, marks_bench_folds_again());
}

static void t_only_the_next_rung_gives_a_piece_up(ctest_t *test) {
    marks_key key = marks_bench_key(CREW_JOB_CODER, CREW_HARD, "slow");
    uint32_t accepted = 0;
    CHECK(test, marks_bench_open());
    for (uint8_t item_end = CREW_ITEM_DONE; item_end <= CREW_ITEM_LIMIT; item_end++) {
        uint64_t run = marks_bench_give_seat(item_end, CREW_JOB_CODER, CREW_HARD, "slow");
        CHECK(test, marks_bench_end_seat(run, CREW_ENDED_DROPPED, item_end));
        run = marks_bench_give_seat(item_end, CREW_JOB_CODER, CREW_HARD, "slow");
        CHECK(test, marks_bench_judge(&(crew_work_judged){.run = run, .item = item_end, .judge = CREW_JUDGE_LANDING,
                                                          .result = CREW_LANDED}));
    }
    marks_bench_pass_days(15);
    accepted = marks_sum(marks_bench_book(), &key, marks_bench_now()).accepted;
    CHECK_EQ_U64(test, accepted, CREW_ITEM_LIMIT - 1);
    CHECK_EQ_U64(test, marks_bench_book()->cells[0].pieces[CREW_ITEM_UP - 1].marks, SCOREBOOK_MARK_GIVEN_UP);
}

static void t_fourteen_day_edges(ctest_t *test) {
    marks_key key = marks_bench_key(CREW_JOB_CODER, CREW_PLAIN, "alpha");
    uint64_t first;
    uint64_t second;
    scorebook_sums sums;
    crew_work_judged undone = {.judge = CREW_JUDGE_PERSON, .result = CREW_UNDONE};
    CHECK(test, marks_bench_open());
    first = marks_bench_give_seat(1, CREW_JOB_CODER, CREW_PLAIN, "alpha");
    second = marks_bench_give_seat(2, CREW_JOB_CODER, CREW_PLAIN, "alpha");
    CHECK(test, marks_bench_judge(&(crew_work_judged){.run = first, .item = 1, .judge = CREW_JUDGE_LANDING,
                                                      .result = CREW_LANDED}));
    CHECK(test, marks_bench_judge(&(crew_work_judged){.run = second, .item = 2, .judge = CREW_JUDGE_LANDING,
                                                      .result = CREW_LANDED}));
    marks_bench_pass_us(MARKS_BENCH_TRIAL_US);
    undone.run = first;
    undone.item = 1;
    CHECK(test, marks_bench_judge(&undone));
    marks_bench_pass_us(1);
    undone.run = second;
    undone.item = 2;
    CHECK(test, marks_bench_judge(&undone));
    marks_bench_pass_days(1);
    sums = marks_sum(marks_bench_book(), &key, marks_bench_now());
    CHECK_EQ_U64(test, sums.pieces, 2);
    CHECK_EQ_U64(test, sums.accepted, 1);
    CHECK_EQ_U64(test, sums.open, 0);
}

static void t_passed_is_not_accepted_and_given_up(ctest_t *test) {
    marks_key key = marks_bench_key(CREW_JOB_CODER, CREW_PLAIN, "alpha");
    uint64_t run_one;
    uint64_t run_two;
    uint64_t run_three;
    scorebook_sums sums;
    CHECK(test, marks_bench_open());
    run_one = marks_bench_give_seat(1, CREW_JOB_CODER, CREW_PLAIN, "alpha");
    run_two = marks_bench_give_seat(2, CREW_JOB_CODER, CREW_PLAIN, "alpha");
    run_three = marks_bench_give_seat(3, CREW_JOB_CODER, CREW_PLAIN, "alpha");
    CHECK(test, marks_bench_judge(&(crew_work_judged){.run = run_one, .item = 1, .judge = CREW_JUDGE_LANDING,
                                                      .result = CREW_PASSED}));
    CHECK(test, marks_bench_judge(&(crew_work_judged){.run = run_one, .item = 1, .judge = CREW_JUDGE_LANDING,
                                                      .result = CREW_UNDONE}));
    CHECK_EQ_U64(test, marks_bench_book()->bad_judgements, 1);
    CHECK(test, marks_bench_end_seat(run_two, CREW_ENDED_DONE, CREW_ITEM_UP));
    CHECK(test, marks_bench_end_seat(run_three, CREW_ENDED_DROPPED, CREW_ITEM_WORK_FAULT));
    marks_bench_pass_days(20);
    sums = marks_sum(marks_bench_book(), &key, marks_bench_now());
    CHECK_EQ_U64(test, sums.pieces, 3);
    CHECK_EQ_U64(test, sums.accepted, 0);
    CHECK_EQ_U64(test, sums.open, 2);
}

static void t_first_check_and_cost_replacement(ctest_t *test) {
    marks_key key = marks_bench_key(CREW_JOB_CODER, CREW_PLAIN, "alpha");
    uint64_t run;
    scorebook_sums sums;
    scorebook_price price;
    uint8_t both = CREW_COST_KNOWN_PRICE | CREW_COST_KNOWN_SHARE;
    CHECK(test, marks_bench_open());
    run = marks_bench_give_seat(10, CREW_JOB_CODER, CREW_PLAIN, "alpha");
    CHECK(test, marks_bench_judge(&(crew_work_judged){.run = run, .item = 10, .judge = CREW_JUDGE_CHECKS,
                                                      .result = CREW_PASSED}));
    CHECK(test, marks_bench_judge(&(crew_work_judged){.run = run, .item = 10, .judge = CREW_JUDGE_CHECKS,
                                                      .result = CREW_SENT_BACK}));
    CHECK_EQ_U64(test, marks_look(marks_bench_book(), &key, SCOREBOOK_GREEN_AT_ONCE, marks_bench_now()).hits, 1);
    CHECK_EQ_U64(test, marks_look(marks_bench_book(), &key, SCOREBOOK_NEVER_SENT_BACK, marks_bench_now()).pieces, 0);
    CHECK(test, marks_bench_cost(&(marks_bench_cost_req){run, 10, 500, 1000, both, {0}}));
    CHECK(test, marks_bench_cost(&(marks_bench_cost_req){run, 10, 700, 2500, both, {0}}));
    sums = marks_sum(marks_bench_book(), &key, marks_bench_now());
    CHECK_EQ_U64(test, sums.tries, 1);
    CHECK_EQ_U64(test, sums.price, 700);
    CHECK_EQ_U64(test, sums.share_ppm, 2500);
    price = marks_expect_price(marks_bench_book(), &key);
    CHECK_EQ_U64(test, price.price, 700);
    CHECK_EQ_U64(test, price.from, SCOREBOOK_FROM_JOB);
    CHECK(test, marks_bench_cost(&(marks_bench_cost_req){run, 10, 999, 3000, CREW_COST_KNOWN_SHARE, {0}}));
    sums = marks_sum(marks_bench_book(), &key, marks_bench_now());
    CHECK_EQ_U64(test, sums.price, 0);
    CHECK_EQ_U64(test, sums.share_ppm, 3000);
    CHECK_EQ_U64(test, marks_expect_price(marks_bench_book(), &key).from, SCOREBOOK_FROM_NOTHING);
    CHECK(test, marks_bench_folds_again());
}

static void check_price_saturation(ctest_t *test, const marks_key *key) {
    uint64_t first_run;
    uint64_t second_run;
    uint64_t third_run;
    CHECK(test, marks_bench_open());
    first_run = marks_bench_give_seat(1, CREW_JOB_CODER, CREW_PLAIN, "alpha");
    second_run = marks_bench_give_seat(1, CREW_JOB_CODER, CREW_PLAIN, "alpha");
    third_run = marks_bench_give_seat(1, CREW_JOB_CODER, CREW_PLAIN, "alpha");
    CHECK(test, marks_bench_cost(&(marks_bench_cost_req){first_run, 1, (uint64_t)INT64_MAX, 0,
                                                         CREW_COST_KNOWN_PRICE, {0}}));
    CHECK(test, marks_bench_cost(&(marks_bench_cost_req){second_run, 1, (uint64_t)INT64_MAX, 0,
                                                         CREW_COST_KNOWN_PRICE, {0}}));
    CHECK(test, marks_bench_cost(&(marks_bench_cost_req){third_run, 1, 10, 0, CREW_COST_KNOWN_PRICE, {0}}));
    CHECK_EQ_U64(test, marks_sum(marks_bench_book(), key, marks_bench_now()).price, UINT64_MAX);
    CHECK(test, marks_bench_cost(&(marks_bench_cost_req){first_run, 1, 100, 0, CREW_COST_KNOWN_PRICE, {0}}));
    CHECK_EQ_U64(test, marks_sum(marks_bench_book(), key, marks_bench_now()).price, (uint64_t)INT64_MAX + 110u);
}

static void check_share_saturation(ctest_t *test, const marks_key *key) {
    uint64_t first_run;
    uint64_t second_run;
    CHECK(test, marks_bench_open());
    first_run = marks_bench_give_seat(1, CREW_JOB_CODER, CREW_PLAIN, "alpha");
    second_run = marks_bench_give_seat(1, CREW_JOB_CODER, CREW_PLAIN, "alpha");
    CHECK(test, marks_bench_cost(&(marks_bench_cost_req){first_run, 1, 0, 3000000000u, CREW_COST_KNOWN_SHARE, {0}}));
    CHECK(test, marks_bench_cost(&(marks_bench_cost_req){second_run, 1, 0, 2000000000u, CREW_COST_KNOWN_SHARE, {0}}));
    CHECK_EQ_U64(test, marks_sum(marks_bench_book(), key, marks_bench_now()).share_ppm, UINT32_MAX);
    CHECK(test, marks_bench_cost(&(marks_bench_cost_req){first_run, 1, 0, 100u, CREW_COST_KNOWN_SHARE, {0}}));
    CHECK_EQ_U64(test, marks_sum(marks_bench_book(), key, marks_bench_now()).share_ppm, 2000000100u);
    CHECK(test, marks_bench_folds_again());
}

static void t_cost_replacement_after_saturation(ctest_t *test) {
    marks_key key = marks_bench_key(CREW_JOB_CODER, CREW_PLAIN, "alpha");
    check_price_saturation(test, &key);
    check_share_saturation(test, &key);
}

static void t_compare_and_bad_refs(ctest_t *test) {
    marks_key good = marks_bench_key(CREW_JOB_CODER, CREW_PLAIN, "good");
    marks_key poor = marks_bench_key(CREW_JOB_CODER, CREW_PLAIN, "poor");
    marks_pair forward = {&good, &poor};
    marks_pair backward = {&poor, &good};
    CHECK(test, marks_bench_open());
    for (uint64_t idx = 1; idx <= 30; idx++) {
        uint64_t good_run = marks_bench_give_seat(idx, CREW_JOB_CODER, CREW_PLAIN, "good");
        uint64_t poor_run = marks_bench_give_seat(idx + 100, CREW_JOB_CODER, CREW_PLAIN, "poor");
        CHECK(test, marks_bench_judge(&(crew_work_judged){.run = good_run, .item = idx, .judge = CREW_JUDGE_CHECKS,
                                                          .result = CREW_PASSED}));
        CHECK(test, marks_bench_judge(&(crew_work_judged){.run = poor_run, .item = idx + 100,
                                                          .judge = CREW_JUDGE_CHECKS, .result = CREW_SENT_BACK}));
        CHECK(test, marks_bench_cost(&(marks_bench_cost_req){good_run, idx, idx * 100, 0, CREW_COST_KNOWN_PRICE, {0}}));
    }
    CHECK_EQ_U64(test, marks_compare(marks_bench_book(), &forward, SCOREBOOK_GREEN_AT_ONCE, marks_bench_now()),
                 SCOREBOOK_BETTER);
    CHECK_EQ_U64(test, marks_compare(marks_bench_book(), &backward, SCOREBOOK_GREEN_AT_ONCE, marks_bench_now()),
                 SCOREBOOK_WORSE);
    CHECK_EQ_U64(test, marks_expect_price(marks_bench_book(), &good).price, 2700);
    CHECK_EQ_U64(test, marks_expect_price(marks_bench_book(), &good).from, SCOREBOOK_FROM_CELL);
    CHECK(test, marks_bench_cost(&(marks_bench_cost_req){9999, 1, 100, 0, CREW_COST_KNOWN_PRICE, {0}}));
    CHECK_EQ_U64(test, marks_bench_book()->unknown_runs, 1);
    CHECK(test, marks_bench_cost(&(marks_bench_cost_req){1, 9999, 100, 0, CREW_COST_KNOWN_PRICE, {0}}));
    CHECK_EQ_U64(test, marks_bench_book()->bad_costs, 1);
    CHECK(test, marks_bench_judge(&(crew_work_judged){.run = 1, .item = 9999, .judge = CREW_JUDGE_LANDING,
                                                      .result = CREW_LANDED}));
    CHECK_EQ_U64(test, marks_bench_book()->bad_judgements, 1);
}

typedef struct price_batch {
    uint64_t first_item;
    uint64_t first_price;
    uint32_t runs;
    uint32_t runs_per_item;
    uint8_t job;
    uint8_t work_class;
    uint8_t reserved[6];
    const char *model;
} price_batch;

static bool price_runs(const price_batch *batch) {
    for (uint32_t idx = 0; idx < batch->runs; idx++) {
        uint64_t item = batch->first_item + idx / batch->runs_per_item;
        uint64_t run = marks_bench_give_seat(item, batch->job, batch->work_class, batch->model);
        marks_bench_cost_req cost = {.run = run, .item = item, .list_price = batch->first_price + idx * UINT64_C(100),
                                     .known = CREW_COST_KNOWN_PRICE};
        if (run == 0 || !marks_bench_cost(&cost)) return false;
    }
    return true;
}

static void check_price(ctest_t *test, const char *model, uint64_t price, scorebook_from from) {
    marks_key key = marks_bench_key(CREW_JOB_CODER, CREW_PLAIN, model);
    scorebook_price found = marks_expect_price(marks_bench_book(), &key);
    CHECK_EQ_U64(test, found.price, price);
    CHECK_EQ_U64(test, found.from, from);
}

static void t_the_price_is_of_one_run(ctest_t *test) {
    price_batch batch = {.first_item = 1, .first_price = 100, .runs = 20, .runs_per_item = 2, .job = CREW_JOB_CODER,
                         .work_class = CREW_PLAIN, .model = "alpha"};
    CHECK(test, marks_bench_open());
    CHECK(test, price_runs(&batch));
    check_price(test, "alpha", 1800, SCOREBOOK_FROM_CELL);
    for (uint64_t item = 100; item < 100 + SCOREBOOK_PIECES; item++) {
        CHECK(test, marks_bench_give_seat(item, CREW_JOB_CODER, CREW_PLAIN, "alpha") != 0);
    }
    check_price(test, "alpha", 1800, SCOREBOOK_FROM_CELL);
    CHECK(test, marks_bench_folds_again());
}

static void t_few_prices_take_the_highest_run_of_the_job(ctest_t *test) {
    price_batch batch = {.first_item = 1, .first_price = 100, .runs = 9, .runs_per_item = 3, .job = CREW_JOB_CODER,
                         .work_class = CREW_PLAIN, .model = "alpha"};
    price_batch hard = {.first_item = 50, .first_price = 5000, .runs = 2, .runs_per_item = 2, .job = CREW_JOB_CODER,
                        .work_class = CREW_HARD, .model = "alpha"};
    price_batch beta = {.first_item = 60, .first_price = 7000, .runs = 2, .runs_per_item = 2, .job = CREW_JOB_CODER,
                        .work_class = CREW_PLAIN, .model = "beta"};
    price_batch reader = {.first_item = 70, .first_price = 9000, .runs = 2, .runs_per_item = 2, .job = CREW_JOB_READER,
                          .work_class = CREW_PLAIN, .model = "alpha"};
    CHECK(test, marks_bench_open());
    CHECK(test, price_runs(&batch));
    check_price(test, "alpha", 900, SCOREBOOK_FROM_JOB);
    CHECK(test, price_runs(&hard) && price_runs(&reader));
    check_price(test, "alpha", 5100, SCOREBOOK_FROM_JOB);
    CHECK(test, price_runs(&beta));
    check_price(test, "alpha", 7100, SCOREBOOK_FROM_JOB);
    check_price(test, "never seen", 7100, SCOREBOOK_FROM_JOB);
    batch.first_price = 1000;
    batch.runs = 1;
    CHECK(test, price_runs(&batch));
    check_price(test, "alpha", 900, SCOREBOOK_FROM_CELL);
}

CTEST_SUITE("marks_judge",
            {"landed_then_taken_back", t_landed_then_taken_back},
            {"taken_back_after_many_other_seats", t_taken_back_after_many_other_seats},
            {"only_the_next_rung_gives_a_piece_up", t_only_the_next_rung_gives_a_piece_up},
            {"fourteen_day_edges", t_fourteen_day_edges},
            {"passed_is_not_accepted_and_given_up", t_passed_is_not_accepted_and_given_up},
            {"first_check_and_cost_replacement", t_first_check_and_cost_replacement},
            {"cost_replacement_after_saturation", t_cost_replacement_after_saturation},
            {"compare_and_bad_refs", t_compare_and_bad_refs},
            {"the_price_is_of_one_run", t_the_price_is_of_one_run},
            {"few_prices_take_the_highest_run_of_the_job", t_few_prices_take_the_highest_run_of_the_job})
