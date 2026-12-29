#ifndef SYSTEMS_FACTORY_CREW_WORK_COSTS_TESTS_COSTS_BENCH_H
#define SYSTEMS_FACTORY_CREW_WORK_COSTS_TESTS_COSTS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/factory_crew/work/costs/costs.h"

enum {
    BENCH_PERSON = 1,
    BENCH_OTHER_PERSON = 2,
    BENCH_ACCOUNT = 10,
    BENCH_OTHER_ACCOUNT = 11,
    BENCH_PURSE = 20,
    BENCH_GOAL = 100,
    BENCH_ITEM = 200,
    BENCH_TALK = 300,
    BENCH_POINT = 10000
};

static const int64_t BENCH_START_US = INT64_C(1700000000000000);
static const int64_t BENCH_DAY_US = INT64_C(86400000000);
static const int64_t BENCH_SECOND_US = INT64_C(1000000);

typedef struct bench_given_spec {
    uint64_t item;
    uint64_t goal;
    uint64_t account;
    uint64_t person;
    uint8_t job;
    uint8_t program;
    const char *model;
} bench_given_spec;

typedef struct bench_limit_spec {
    uint64_t account;
    uint8_t window;
    uint8_t group;
    uint32_t used_ppm;
    int64_t resets_us;
    uint8_t known;
} bench_limit_spec;

typedef struct bench_purse_spec {
    uint64_t purse;
    uint64_t run;
    uint64_t answer;
    uint64_t amount;
    uint8_t basis;
} bench_purse_spec;

__attribute__((warn_unused_result)) bool costs_bench_open(void);
__attribute__((warn_unused_result)) const costs_book *costs_bench_book(void);
__attribute__((warn_unused_result)) int64_t costs_bench_now(void);
void costs_bench_pass(int64_t seconds);
void costs_bench_set_time(int64_t time_us);
__attribute__((warn_unused_result)) uint64_t costs_bench_next_seq(void);

__attribute__((warn_unused_result)) uint8_t costs_bench_price(uint64_t goal, uint64_t person, uint8_t caller, uint64_t price_ppm);
__attribute__((warn_unused_result)) uint64_t costs_bench_bill_ask(uint64_t person, uint64_t purse, uint64_t amount, int64_t until_us);
__attribute__((warn_unused_result)) uint64_t costs_bench_given(const bench_given_spec *spec);
__attribute__((warn_unused_result)) bool costs_bench_ended(uint64_t run, uint64_t account, uint64_t tokens);
__attribute__((warn_unused_result)) bool costs_bench_fold_cost(const crew_seat_cost *cost);
__attribute__((warn_unused_result)) bool costs_bench_fold_goal_priced(uint64_t goal, uint64_t person, uint32_t price_ppm);
__attribute__((warn_unused_result)) bool costs_bench_fold_goal_over(uint64_t goal, uint32_t used_ppm, uint32_t price_ppm);
__attribute__((warn_unused_result)) bool costs_bench_limit(const bench_limit_spec *spec);
__attribute__((warn_unused_result)) bool costs_bench_purse_used(const bench_purse_spec *spec);

__attribute__((warn_unused_result)) uint32_t costs_bench_count(uint16_t kind);
__attribute__((warn_unused_result)) bool costs_bench_output(uint16_t kind, uint32_t which, void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) bool costs_bench_folds_again(void);

#endif
