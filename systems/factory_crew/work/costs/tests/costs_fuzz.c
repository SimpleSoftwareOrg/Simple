#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "systems/factory_crew/work/costs/tests/costs_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { OP_BYTES = 8, OPS_MOST = 64, ACCOUNTS = 4, GOALS = 8, PERSONS = 4 };

typedef void (*fuzz_op)(const uint8_t *code);

static void require(bool holds) {
    if (!holds) abort();
}

static void check_book(const costs_book *book) {
    for (uint32_t index = 0; index < COSTS_GOALS; index++) {
        const costs_goal *goal = &book->goals[index];
        if (goal->goal == 0) continue;
        require(costs_find_goal(book, goal->goal) == goal);
        require(!goal->over || goal->priced != 0);
    }
    for (uint32_t index = 0; index < COSTS_RUNS; index++) {
        const costs_run *run = &book->runs[index];
        costs_run_view view;
        if (run->run == 0) continue;
        require(costs_run_view_of(book, run->run, &view));
        if ((view.known & CREW_COST_KNOWN_PRICE) == 0) require(view.list_price == UINT64_MAX);
        if ((view.known & CREW_COST_KNOWN_MONEY) == 0) require(view.money_paid == UINT64_MAX);
        if ((view.known & CREW_COST_KNOWN_SHARE) == 0) require(view.share_ppm == UINT32_MAX);
    }
}

static void check_windows(const costs_book *book) {
    for (uint32_t index = 0; index < COSTS_WINDOWS; index++) {
        const costs_window *window = &book->windows[index];
        require(window->before_ppm <= window->highest_ppm && window->highest_ppm <= SHARESPLIT_USED_MOST_PPM);
        require(window->account != 0 || window->has_before == 0);
    }
}

static uint64_t value_of(const uint8_t *code) {
    return ((uint64_t)code[4] << 8u) | code[5];
}

static void op_price(const uint8_t *code) {
    uint64_t goal = 1u + (code[2] % GOALS);
    uint64_t person = 1u + (code[3] % PERSONS);
    uint8_t caller = (code[6] % 2u) == 0 ? CREW_CALLER_PERSON : CREW_CALLER_PROGRAM;
    require(costs_bench_price(goal, person, caller, value_of(code) * 10) != 0);
}

static void op_given(const uint8_t *code) {
    uint64_t goal = 1u + (code[2] % GOALS);
    bench_given_spec given = {.item = goal, .goal = goal, .account = 1u + (code[1] % ACCOUNTS),
                              .person = 1u + (code[3] % PERSONS),
                              .program = 1u + (code[7] % 3u), .model = (code[7] & 4u) == 0 ? "gemini-x" : "other",
                              .job = (code[6] % 4u) == 0 ? CREW_JOB_ANSWERER : CREW_JOB_CODER};
    require(costs_bench_given(&given) != 0);
}

static void op_ended(const uint8_t *code) {
    uint64_t run = costs_bench_book()->runs[code[2] % COSTS_RUNS].run;
    if (run != 0) require(costs_bench_ended(run, 1u + (code[1] % ACCOUNTS), value_of(code)));
}

static void op_cost(const uint8_t *code) {
    uint64_t run = costs_bench_book()->runs[code[2] % COSTS_RUNS].run;
    uint64_t goal = 1u + (code[2] % GOALS);
    uint64_t value = value_of(code);
    crew_seat_cost cost = {.run = run, .item = goal, .goal = goal, .account = 1u + (code[1] % ACCOUNTS),
                           .fresh_tokens = value, .list_price = value * 100000000, .share_ppm = (value * 10) & UINT32_MAX,
                           .known = code[7] & CREW_COST_KNOWN_ALL};
    if (run != 0) require(costs_bench_fold_cost(&cost));
}

static void op_limit(const uint8_t *code) {
    bench_limit_spec spec = {.account = 1u + (code[1] % ACCOUNTS),
                             .window = (code[6] % 2u) == 0 ? CREW_WINDOW_WEEK : CREW_WINDOW_HOURS,
                             .group = code[3] % 3u,
                             .used_ppm = (value_of(code) * 70) & UINT32_MAX,
                             .resets_us = (int64_t)code[7] * 600000000,
                             .known = (code[6] >> 1u) & (CREW_LIMIT_KNOWN_USED | CREW_LIMIT_KNOWN_RESET)};
    require(costs_bench_limit(&spec));
}

static void op_purse(const uint8_t *code) {
    uint64_t run = costs_bench_book()->runs[code[2] % COSTS_RUNS].run;
    uint64_t answer = (code[7] % 4u) == 0 ? CREW_ANSWER_WHOLE_RUN : (1u + (code[7] % 4u));
    bench_purse_spec spec = {.purse = BENCH_PURSE, .run = run, .answer = answer, .amount = value_of(code) * 5,
                             .basis = answer == CREW_ANSWER_WHOLE_RUN ? CREW_AMOUNT_TOLD : CREW_AMOUNT_COMPUTED};
    if (run != 0) require(costs_bench_purse_used(&spec));
}

static void op_bill_ask(const uint8_t *code) {
    int64_t until_us = INT64_C(1767225600000000) + (int64_t)(code[3] % 6u) * 32 * BENCH_DAY_US;
    require(costs_bench_bill_ask(1u + (code[1] % PERSONS), BENCH_PURSE, value_of(code) * 5, until_us) != 0);
}

static void op_bill(const uint8_t *code) {
    uint64_t answer = costs_bench_book()->bill_asks[code[2] % COSTS_BILL_ASKS].seq;
    bench_purse_spec spec = {.purse = BENCH_PURSE, .run = 0, .answer = answer == 0 ? 1u + code[3] : answer,
                             .amount = value_of(code) * 5, .basis = CREW_AMOUNT_BILL};
    require(costs_bench_purse_used(&spec));
}

static void op_goal_priced(const uint8_t *code) {
    uint64_t goal = 1u + (code[2] % GOALS);
    uint64_t person = 1u + (code[3] % PERSONS);
    uint32_t price_ppm = (value_of(code) * 10) & UINT32_MAX;
    require(costs_bench_fold_goal_priced(goal, person, price_ppm));
}

static void op_goal_over(const uint8_t *code) {
    uint64_t goal_id = 1u + (code[2] % GOALS);
    const costs_goal *goal = costs_find_goal(costs_bench_book(), goal_id);
    if (goal == NULL || goal->priced == 0) return;
    require(costs_bench_fold_goal_over(goal_id, (value_of(code) * 20) & UINT32_MAX, goal->price_ppm));
}

static const fuzz_op fuzz_ops[] = {op_price, op_given, op_ended, op_cost, op_limit, op_purse,
                                   op_bill_ask, op_bill, op_goal_priced, op_goal_over};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t steps = 0;
    require(costs_bench_open());
    for (size_t offset = 0; offset + OP_BYTES <= size && steps < OPS_MOST; offset += OP_BYTES) {
        fuzz_ops[data[offset] % (sizeof fuzz_ops / sizeof fuzz_ops[0])](data + offset);
        check_book(costs_bench_book());
        check_windows(costs_bench_book());
        steps++;
    }
    require(costs_bench_folds_again());
    return 0;
}
