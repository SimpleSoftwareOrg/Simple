#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs_rules/costs_rules.h"

enum { WEIGHTS = 3 };

static int64_t sum_of(const int64_t *shares) {
    return shares[0] + shares[1] + shares[2];
}

static void t_shares_follow_the_estimates_and_the_last_takes_the_cents(ctest_t *test) {
    costs_weight weights[WEIGHTS] = {{7000, true}, {14000, true}, {14000, true}};
    int64_t shares[WEIGHTS];
    CHECK_EQ_U64(test, costs_shares(35100, weights, WEIGHTS, shares), COSTS_SHARES_DONE);
    CHECK_EQ_I64(test, shares[0], 7020);
    CHECK_EQ_I64(test, shares[1], 14040);
    CHECK_EQ_I64(test, shares[2], 14040);
    CHECK_EQ_U64(test, costs_shares(100, weights, WEIGHTS, shares), COSTS_SHARES_DONE);
    CHECK_EQ_I64(test, sum_of(shares), 100);
}

static void t_no_figure_or_all_zero_shares_equally(ctest_t *test) {
    costs_weight none[WEIGHTS] = {{0, false}, {0, false}, {0, false}};
    costs_weight zero[WEIGHTS] = {{0, true}, {0, true}, {0, true}};
    int64_t shares[WEIGHTS];
    CHECK_EQ_U64(test, costs_shares(100, none, WEIGHTS, shares), COSTS_SHARES_DONE);
    CHECK_EQ_I64(test, shares[0], 33);
    CHECK_EQ_I64(test, shares[2], 34);
    CHECK_EQ_U64(test, costs_shares(-100, zero, WEIGHTS, shares), COSTS_SHARES_DONE);
    CHECK_EQ_I64(test, sum_of(shares), -100);
    CHECK_EQ_U64(test, costs_shares(0, zero, WEIGHTS, shares), COSTS_SHARES_DONE);
    CHECK_EQ_I64(test, sum_of(shares), 0);
}

static void t_some_known_or_weights_that_cancel_are_refused(ctest_t *test) {
    costs_weight some[WEIGHTS] = {{1100, true}, {0, false}, {1100, true}};
    costs_weight cancel[WEIGHTS] = {{1100, true}, {-1100, true}, {0, true}};
    int64_t shares[WEIGHTS];
    CHECK_EQ_U64(test, costs_shares(100, some, WEIGHTS, shares), COSTS_SHARES_UNKNOWN_WEIGHT);
    CHECK_EQ_U64(test, costs_shares(100, cancel, WEIGHTS, shares), COSTS_SHARES_BAD);
    CHECK_EQ_U64(test, costs_shares(INT64_MAX, some, WEIGHTS, shares), COSTS_SHARES_BAD);
    CHECK_EQ_U64(test, costs_shares(100, some, 0, shares), COSTS_SHARES_BAD);
}

static void t_days_count_from_monday(ctest_t *test) {
    CHECK_EQ_U64(test, costs_weekday(20790), 3);
    CHECK_EQ_U64(test, costs_weekday(20792), 5);
    CHECK(test, costs_month_start(21244));
    CHECK(test, !costs_month_start(21243));
    CHECK(test, costs_month_start(20819));
}

CTEST_SUITE("costs_shares",
            {"shares_follow_the_estimates_and_the_last_takes_the_cents", t_shares_follow_the_estimates_and_the_last_takes_the_cents},
            {"no_figure_or_all_zero_shares_equally", t_no_figure_or_all_zero_shares_equally},
            {"some_known_or_weights_that_cancel_are_refused", t_some_known_or_weights_that_cancel_are_refused},
            {"days_count_from_monday", t_days_count_from_monday})
