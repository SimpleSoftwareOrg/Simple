#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/recipes/trade_drain/tests/trade_drain_kit.h"

enum { GIN = 9001, TONIC = 9002, LIME = 9003, SYRUP = 9004, CAN = 9005 };
enum { GIN_TONIC = 101, LONG_DRINK = 102, SODA = 103, TICKET = 104, SHOT = 105 };
enum { BOTTLE = 700000, POUR = 40000, PACK = 24000 };

static trade_drain_kit *gin_and_tonic(void) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    trade_drain_recipe *recipe = trade_drain_kit_recipe(kit, GIN_TONIC);
    trade_drain_kit_part(recipe, GIN, POUR);
    trade_drain_kit_part(recipe, TONIC, 1000);
    trade_drain_kit_size(kit, GIN, TRADE_DRAIN_UNIT_ML, BOTTLE);
    return kit;
}

static void check_line(ctest_t *test, const trade_drain_line *line, int64_t amount_milli, int64_t whole) {
    CHECK(test, line != NULL);
    if (line == NULL) return;
    CHECK_EQ_I64(test, line->amount_milli, amount_milli);
    CHECK_EQ_I64(test, line->whole, whole);
}

static void t_no_sold_rows_drain_nothing(ctest_t *test) {
    trade_drain_kit *kit = gin_and_tonic();
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    CHECK_EQ_U64(test, kit->output.line_count, 0);
    CHECK_EQ_U64(test, kit->output.unrecipied_count, 0);
}

static void t_one_part_drains_quantity_times_amount(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    trade_drain_kit_part(trade_drain_kit_recipe(kit, SHOT), GIN, POUR);
    trade_drain_kit_size(kit, GIN, TRADE_DRAIN_UNIT_ML, BOTTLE);
    trade_drain_kit_sold(kit, SHOT, 3000);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    CHECK_EQ_U64(test, kit->output.line_count, 1);
    const trade_drain_line *line = &kit->output.lines[0];
    CHECK_EQ_U64(test, line->stock, GIN);
    CHECK_EQ_I64(test, line->amount_milli, 120000);
    CHECK_EQ_I64(test, line->whole, 0);
    CHECK_EQ_I64(test, line->rest_milli, 120000);
    CHECK_EQ_U64(test, line->unit, TRADE_DRAIN_UNIT_ML);
    CHECK(test, line->sized);
    CHECK_EQ_I64(test, line->size_milli, BOTTLE);
}

static void t_whole_bottles_and_the_remainder(ctest_t *test) {
    trade_drain_kit *kit = gin_and_tonic();
    trade_drain_kit_sold(kit, GIN_TONIC, 20000);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    const trade_drain_line *gin = trade_drain_kit_line(&kit->output, GIN);
    check_line(test, gin, 800000, 1);
    CHECK(test, gin != NULL && gin->rest_milli == 100000);
}

static void t_exactly_one_bottle_has_no_remainder(ctest_t *test) {
    trade_drain_kit *kit = gin_and_tonic();
    trade_drain_kit_sold(kit, GIN_TONIC, 17500);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    const trade_drain_line *gin = trade_drain_kit_line(&kit->output, GIN);
    check_line(test, gin, BOTTLE, 1);
    CHECK(test, gin != NULL && gin->rest_milli == 0);
}

static void t_eight_parts_give_eight_lines_sorted_by_stock(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    trade_drain_recipe *recipe = trade_drain_kit_recipe(kit, LONG_DRINK);
    for (int32_t part = 0; part < 8; part++) trade_drain_kit_part(recipe, (uint32_t)(9008 - part), (part + 1) * 1000);
    trade_drain_kit_sold(kit, LONG_DRINK, 2000);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    CHECK_EQ_U64(test, kit->output.line_count, 8);
    for (uint32_t index = 0; index < 8; index++) {
        CHECK_EQ_U64(test, kit->output.lines[index].stock, 9001 + index);
        CHECK_EQ_I64(test, kit->output.lines[index].amount_milli, (int64_t)(8 - index) * 2000);
    }
}

static void t_a_recipe_of_no_parts_drains_nothing_and_is_not_missing(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    (void)trade_drain_kit_recipe(kit, TICKET);
    trade_drain_kit_sold(kit, TICKET, 5000);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    CHECK_EQ_U64(test, kit->output.line_count, 0);
    CHECK_EQ_U64(test, kit->output.unrecipied_count, 0);
}

static void t_products_sharing_a_stock_add_up(ctest_t *test) {
    trade_drain_kit *kit = gin_and_tonic();
    trade_drain_kit_part(trade_drain_kit_recipe(kit, SHOT), GIN, POUR);
    trade_drain_kit_sold(kit, GIN_TONIC, 2000);
    trade_drain_kit_sold(kit, SHOT, 1000);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    check_line(test, trade_drain_kit_line(&kit->output, GIN), 120000, 0);
    check_line(test, trade_drain_kit_line(&kit->output, TONIC), 2000, 0);
}

static void t_refunds_subtract(ctest_t *test) {
    trade_drain_kit *kit = gin_and_tonic();
    trade_drain_kit_sold(kit, GIN_TONIC, 3000);
    trade_drain_kit_sold(kit, GIN_TONIC, -1000);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    check_line(test, trade_drain_kit_line(&kit->output, GIN), 80000, 0);
    check_line(test, trade_drain_kit_line(&kit->output, TONIC), 2000, 0);
}

static void t_a_net_refund_rounds_whole_bottles_down(ctest_t *test) {
    trade_drain_kit *kit = gin_and_tonic();
    trade_drain_kit_sold(kit, GIN_TONIC, -2500);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    const trade_drain_line *gin = trade_drain_kit_line(&kit->output, GIN);
    check_line(test, gin, -100000, -1);
    CHECK(test, gin != NULL && gin->rest_milli == 600000);
}

static void t_an_unsized_stock_is_flagged(ctest_t *test) {
    trade_drain_kit *kit = gin_and_tonic();
    trade_drain_kit_sold(kit, GIN_TONIC, 4000);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    const trade_drain_line *tonic = trade_drain_kit_line(&kit->output, TONIC);
    check_line(test, tonic, 4000, 0);
    CHECK(test, tonic != NULL && !tonic->sized);
    CHECK(test, tonic != NULL && tonic->unit == TRADE_DRAIN_UNIT_NONE && tonic->size_milli == 0 && tonic->rest_milli == 0);
}

static void t_pieces_count_whole_packs(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    trade_drain_kit_part(trade_drain_kit_recipe(kit, SODA), CAN, 1000);
    trade_drain_kit_size(kit, CAN, TRADE_DRAIN_UNIT_PIECE, PACK);
    trade_drain_kit_sold(kit, SODA, 50000);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    const trade_drain_line *can = trade_drain_kit_line(&kit->output, CAN);
    check_line(test, can, 50000, 2);
    CHECK(test, can != NULL && can->rest_milli == 2000 && can->unit == TRADE_DRAIN_UNIT_PIECE);
}

static void t_half_a_thousandth_rounds_away_from_zero(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    trade_drain_kit_part(trade_drain_kit_recipe(kit, GIN_TONIC), GIN, 500);
    trade_drain_kit_part(trade_drain_kit_recipe(kit, LONG_DRINK), TONIC, 499);
    trade_drain_kit_part(trade_drain_kit_recipe(kit, SODA), LIME, 500);
    trade_drain_kit_part(trade_drain_kit_recipe(kit, SHOT), SYRUP, 499);
    trade_drain_kit_sold(kit, GIN_TONIC, 1);
    trade_drain_kit_sold(kit, LONG_DRINK, 1);
    trade_drain_kit_sold(kit, SODA, -1);
    trade_drain_kit_sold(kit, SHOT, -1);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    check_line(test, trade_drain_kit_line(&kit->output, GIN), 1, 0);
    check_line(test, trade_drain_kit_line(&kit->output, TONIC), 0, 0);
    check_line(test, trade_drain_kit_line(&kit->output, LIME), -1, 0);
    check_line(test, trade_drain_kit_line(&kit->output, SYRUP), 0, 0);
}

static void t_rounding_happens_once_per_stock(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    trade_drain_kit_part(trade_drain_kit_recipe(kit, GIN_TONIC), GIN, 400);
    trade_drain_kit_part(trade_drain_kit_recipe(kit, SHOT), GIN, 400);
    trade_drain_kit_sold(kit, GIN_TONIC, 1);
    trade_drain_kit_sold(kit, SHOT, 1);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    check_line(test, trade_drain_kit_line(&kit->output, GIN), 1, 0);
}

static void t_products_without_a_recipe_are_listed(ctest_t *test) {
    trade_drain_kit *kit = gin_and_tonic();
    trade_drain_kit_sold(kit, 205, 2000);
    trade_drain_kit_sold(kit, 203, 1000);
    trade_drain_kit_sold(kit, GIN_TONIC, 1000);
    trade_drain_kit_sold(kit, 205, 500);
    trade_drain_kit_sold(kit, 203, -1000);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    CHECK_EQ_U64(test, kit->output.unrecipied_count, 2);
    CHECK_EQ_U64(test, kit->output.unrecipied[0].product, 203);
    CHECK_EQ_I64(test, kit->output.unrecipied[0].quantity_milli, 0);
    CHECK_EQ_U64(test, kit->output.unrecipied[1].product, 205);
    CHECK_EQ_I64(test, kit->output.unrecipied[1].quantity_milli, 2500);
    CHECK_EQ_U64(test, kit->output.line_count, 2);
}

static void t_sizes_of_stocks_not_drained_add_no_lines(ctest_t *test) {
    trade_drain_kit *kit = gin_and_tonic();
    trade_drain_kit_size(kit, CAN, TRADE_DRAIN_UNIT_PIECE, PACK);
    trade_drain_kit_sold(kit, GIN_TONIC, 1000);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    CHECK_EQ_U64(test, kit->output.line_count, 2);
    CHECK(test, trade_drain_kit_line(&kit->output, CAN) == NULL);
}

static void t_a_run_empties_the_output_first(ctest_t *test) {
    trade_drain_kit *kit = gin_and_tonic();
    memset(&kit->output, 0x5a, sizeof kit->output);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    CHECK_EQ_U64(test, kit->output.line_count, 0);
    CHECK_EQ_U64(test, kit->output.unrecipied_count, 0);
    CHECK_EQ_U64(test, kit->output.lines[0].stock, 0);
}

static void t_a_zero_quantity_still_names_its_stock(ctest_t *test) {
    trade_drain_kit *kit = gin_and_tonic();
    trade_drain_kit_sold(kit, GIN_TONIC, 0);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    CHECK_EQ_U64(test, kit->output.line_count, 2);
    check_line(test, trade_drain_kit_line(&kit->output, GIN), 0, 0);
}

CTEST_SUITE("trade_drain_run",
    {"no_sold_rows_drain_nothing", t_no_sold_rows_drain_nothing},
    {"one_part_drains_quantity_times_amount", t_one_part_drains_quantity_times_amount},
    {"whole_bottles_and_the_remainder", t_whole_bottles_and_the_remainder},
    {"exactly_one_bottle_has_no_remainder", t_exactly_one_bottle_has_no_remainder},
    {"eight_parts_give_eight_lines_sorted_by_stock", t_eight_parts_give_eight_lines_sorted_by_stock},
    {"a_recipe_of_no_parts_drains_nothing_and_is_not_missing", t_a_recipe_of_no_parts_drains_nothing_and_is_not_missing},
    {"products_sharing_a_stock_add_up", t_products_sharing_a_stock_add_up},
    {"refunds_subtract", t_refunds_subtract},
    {"a_net_refund_rounds_whole_bottles_down", t_a_net_refund_rounds_whole_bottles_down},
    {"an_unsized_stock_is_flagged", t_an_unsized_stock_is_flagged},
    {"pieces_count_whole_packs", t_pieces_count_whole_packs},
    {"half_a_thousandth_rounds_away_from_zero", t_half_a_thousandth_rounds_away_from_zero},
    {"rounding_happens_once_per_stock", t_rounding_happens_once_per_stock},
    {"products_without_a_recipe_are_listed", t_products_without_a_recipe_are_listed},
    {"sizes_of_stocks_not_drained_add_no_lines", t_sizes_of_stocks_not_drained_add_no_lines},
    {"a_run_empties_the_output_first", t_a_run_empties_the_output_first},
    {"a_zero_quantity_still_names_its_stock", t_a_zero_quantity_still_names_its_stock})
