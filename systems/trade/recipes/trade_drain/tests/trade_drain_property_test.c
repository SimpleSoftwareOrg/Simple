#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/trade/recipes/trade_drain/tests/trade_drain_model.h"

enum { CASE_BYTES = 2048, CASES = 400 };

static uint8_t case_bytes[CASE_BYTES];

static uint64_t next_random(uint64_t *state) {
    *state += 0x9e3779b97f4a7c15u;
    uint64_t mixed = *state;
    mixed = (mixed ^ (mixed >> 30)) * 0xbf58476d1ce4e5b9u;
    mixed = (mixed ^ (mixed >> 27)) * 0x94d049bb133111ebu;
    return mixed ^ (mixed >> 31);
}

static trade_drain_model_case reach_case;
static trade_drain_output reach_output;

static void fill_case(uint64_t *state, uint8_t flags) {
    for (uint32_t index = 0; index < CASE_BYTES; index++) case_bytes[index] = (uint8_t)next_random(state);
    case_bytes[0] = (uint8_t)((case_bytes[0] & 0xf8u) | flags);
}

static uint32_t run_cases(uint8_t flags, uint64_t seed) {
    uint64_t state = seed;
    uint32_t failed = 0;
    for (uint32_t number = 0; number < CASES; number++) {
        fill_case(&state, flags);
        if (!trade_drain_model_check(case_bytes, (size_t)(next_random(&state) % CASE_BYTES))) failed++;
    }
    return failed;
}

static void t_narrow_stocks_agree_with_the_model(ctest_t *test) {
    CHECK_EQ_U64(test, run_cases(0, 11), 0);
}

static void t_wide_stocks_agree_with_the_model(ctest_t *test) {
    CHECK_EQ_U64(test, run_cases(1, 12), 0);
}

static void t_whole_quantities_add_up_exactly_over_halves(ctest_t *test) {
    CHECK_EQ_U64(test, run_cases(2, 13), 0);
    CHECK_EQ_U64(test, run_cases(3, 14), 0);
}

static void t_loose_values_agree_with_the_model(ctest_t *test) {
    CHECK_EQ_U64(test, run_cases(4, 15), 0);
    CHECK_EQ_U64(test, run_cases(5, 16), 0);
    CHECK_EQ_U64(test, run_cases(7, 17), 0);
}

static void t_the_cases_reach_every_result(ctest_t *test) {
    uint32_t reached[4] = {0, 0, 0, 0};
    uint64_t state = 21;
    for (uint32_t number = 0; number < CASES * 2; number++) {
        fill_case(&state, (uint8_t)(number % 8u));
        trade_drain_model_decode(case_bytes, CASE_BYTES, &reach_case);
        trade_drain_rc result = trade_drain_model_expect(&reach_case.input, &reach_output);
        if ((uint32_t)result < 4u) reached[result]++;
    }
    CHECK(test, reached[TRADE_DRAIN_OK] >= 100);
    CHECK(test, reached[TRADE_DRAIN_ARG] >= 10);
    CHECK(test, reached[TRADE_DRAIN_OVERFLOW] >= 10);
    CHECK(test, reached[TRADE_DRAIN_FULL] >= 1);
}

CTEST_SUITE("trade_drain_property",
    {"narrow_stocks_agree_with_the_model", t_narrow_stocks_agree_with_the_model},
    {"wide_stocks_agree_with_the_model", t_wide_stocks_agree_with_the_model},
    {"whole_quantities_add_up_exactly_over_halves", t_whole_quantities_add_up_exactly_over_halves},
    {"loose_values_agree_with_the_model", t_loose_values_agree_with_the_model},
    {"the_cases_reach_every_result", t_the_cases_reach_every_result})
