#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/trade/recipes/trade_drain/tests/trade_drain_kit.h"

enum { GIN = 9001, BIG = 101, SMALL = 102, BOTTLE = 700000 };

static trade_drain_kit *stocks_drained(uint32_t stocks) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    trade_drain_recipe *recipe = NULL;
    for (uint32_t stock = 1; stock <= stocks; stock++) {
        uint32_t product = (stock - 1) / 8 + 1;
        if ((stock - 1) % 8 == 0) recipe = trade_drain_kit_recipe(kit, product);
        trade_drain_kit_part(recipe, stock, 1000);
        if ((stock - 1) % 8 == 0) trade_drain_kit_sold(kit, product, 1000);
    }
    return kit;
}

static trade_drain_kit *near_the_limit(int32_t sign, int32_t last_quantity) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    trade_drain_kit_part(trade_drain_kit_recipe(kit, BIG), GIN, INT32_MAX);
    trade_drain_kit_part(trade_drain_kit_recipe(kit, SMALL), GIN, 1);
    trade_drain_kit_size(kit, GIN, TRADE_DRAIN_UNIT_ML, BOTTLE);
    trade_drain_kit_sold(kit, BIG, sign * INT32_MAX);
    trade_drain_kit_sold(kit, BIG, sign * INT32_MAX);
    trade_drain_kit_sold(kit, BIG, sign * 4);
    trade_drain_kit_sold(kit, SMALL, sign * last_quantity);
    return kit;
}

static void t_result_codes_and_units_have_fixed_values(ctest_t *test) {
    CHECK_EQ_U64(test, TRADE_DRAIN_OK, 0);
    CHECK_EQ_U64(test, TRADE_DRAIN_ARG, 1);
    CHECK_EQ_U64(test, TRADE_DRAIN_OVERFLOW, 2);
    CHECK_EQ_U64(test, TRADE_DRAIN_FULL, 3);
    CHECK_EQ_U64(test, TRADE_DRAIN_UNIT_NONE, 0);
    CHECK_EQ_U64(test, TRADE_DRAIN_UNIT_ML, 1);
    CHECK_EQ_U64(test, TRADE_DRAIN_UNIT_PIECE, 2);
}

static void t_256_stocks_are_drained(ctest_t *test) {
    trade_drain_kit *kit = stocks_drained(256);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    CHECK_EQ_U64(test, kit->output.line_count, 256);
    CHECK_EQ_U64(test, kit->output.lines[255].stock, 256);
    CHECK_EQ_I64(test, kit->output.lines[255].amount_milli, 1000);
}

static void t_a_257th_stock_is_full_and_empties_the_output(ctest_t *test) {
    trade_drain_kit *kit = stocks_drained(257);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_FULL);
    CHECK_EQ_U64(test, kit->output.line_count, 0);
    CHECK_EQ_U64(test, kit->output.unrecipied_count, 0);
}

static void t_stocks_of_recipes_not_sold_take_no_room(ctest_t *test) {
    trade_drain_kit *kit = stocks_drained(257);
    kit->sold[32].product = 999;
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    CHECK_EQ_U64(test, kit->output.line_count, 256);
    CHECK_EQ_U64(test, kit->output.unrecipied_count, 1);
}

static void t_gains_up_to_the_int64_limit_fit(ctest_t *test) {
    trade_drain_kit *kit = near_the_limit(1, 1);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    CHECK_EQ_I64(test, kit->output.lines[0].amount_milli, 9223372036854776);
    CHECK_EQ_I64(test, kit->output.lines[0].whole, 13176245766);
    CHECK_EQ_I64(test, kit->output.lines[0].rest_milli, 654776);
}

static void t_one_millionth_past_the_limit_overflows(ctest_t *test) {
    trade_drain_kit *kit = near_the_limit(1, 2);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OVERFLOW);
    CHECK_EQ_U64(test, kit->output.line_count, 0);
}

static void t_returns_down_to_minus_the_limit_fit(ctest_t *test) {
    trade_drain_kit *kit = near_the_limit(-1, 1);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    CHECK_EQ_I64(test, kit->output.lines[0].amount_milli, -9223372036854776);
    CHECK_EQ_I64(test, kit->output.lines[0].whole, -13176245767);
    CHECK_EQ_I64(test, kit->output.lines[0].rest_milli, 45224);
}

static void t_one_returned_millionth_past_the_limit_overflows(ctest_t *test) {
    trade_drain_kit *kit = near_the_limit(-1, 2);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OVERFLOW);
    CHECK_EQ_U64(test, kit->output.line_count, 0);
}

static void t_gains_and_returns_at_their_limits_net_to_zero(ctest_t *test) {
    trade_drain_kit *kit = near_the_limit(-1, 1);
    for (uint32_t row = 0; row < 4; row++) {
        trade_drain_kit_sold(kit, kit->sold[row].product, -kit->sold[row].quantity_milli);
    }
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    CHECK_EQ_I64(test, kit->output.lines[0].amount_milli, 0);
    CHECK_EQ_I64(test, kit->output.lines[0].whole, 0);
}

static void t_the_most_negative_quantity_is_exact(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    trade_drain_kit_part(trade_drain_kit_recipe(kit, BIG), GIN, INT32_MAX);
    trade_drain_kit_sold(kit, BIG, INT32_MIN);
    trade_drain_kit_sold(kit, 77, INT32_MIN);
    trade_drain_kit_sold(kit, 77, INT32_MIN);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    CHECK_EQ_I64(test, kit->output.lines[0].amount_milli, -4611686016279904);
    CHECK_EQ_I64(test, kit->output.unrecipied[0].quantity_milli, -4294967296);
}

static void t_full_is_reported_before_overflow(ctest_t *test) {
    trade_drain_kit *kit = stocks_drained(257);
    trade_drain_kit_part(trade_drain_kit_recipe(kit, 500), GIN, INT32_MAX);
    for (uint32_t row = 0; row < 3; row++) trade_drain_kit_sold(kit, 500, INT32_MAX);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_FULL);
}

CTEST_SUITE("trade_drain_limit",
    {"result_codes_and_units_have_fixed_values", t_result_codes_and_units_have_fixed_values},
    {"256_stocks_are_drained", t_256_stocks_are_drained},
    {"a_257th_stock_is_full_and_empties_the_output", t_a_257th_stock_is_full_and_empties_the_output},
    {"stocks_of_recipes_not_sold_take_no_room", t_stocks_of_recipes_not_sold_take_no_room},
    {"gains_up_to_the_int64_limit_fit", t_gains_up_to_the_int64_limit_fit},
    {"one_millionth_past_the_limit_overflows", t_one_millionth_past_the_limit_overflows},
    {"returns_down_to_minus_the_limit_fit", t_returns_down_to_minus_the_limit_fit},
    {"one_returned_millionth_past_the_limit_overflows", t_one_returned_millionth_past_the_limit_overflows},
    {"gains_and_returns_at_their_limits_net_to_zero", t_gains_and_returns_at_their_limits_net_to_zero},
    {"the_most_negative_quantity_is_exact", t_the_most_negative_quantity_is_exact},
    {"full_is_reported_before_overflow", t_full_is_reported_before_overflow})
