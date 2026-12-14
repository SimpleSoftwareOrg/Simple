#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/trade/recipes/trade_drain/tests/trade_drain_kit.h"

enum { GIN = 9001, TONIC = 9002, GIN_TONIC = 101, SHOT = 105, BOTTLE = 700000, POUR = 40000 };

static trade_drain_kit *valid_night(void) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    trade_drain_recipe *recipe = trade_drain_kit_recipe(kit, GIN_TONIC);
    trade_drain_kit_part(recipe, GIN, POUR);
    trade_drain_kit_part(recipe, TONIC, 1000);
    trade_drain_kit_size(kit, GIN, TRADE_DRAIN_UNIT_ML, BOTTLE);
    trade_drain_kit_sold(kit, GIN_TONIC, 2000);
    return kit;
}

static void check_refused(ctest_t *test, trade_drain_kit *kit) {
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_ARG);
    CHECK_EQ_U64(test, kit->output.line_count, 0);
    CHECK_EQ_U64(test, kit->output.unrecipied_count, 0);
}

static void t_the_valid_night_runs(ctest_t *test) {
    trade_drain_kit *kit = valid_night();
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    CHECK_EQ_U64(test, kit->output.line_count, 2);
}

static void t_missing_input_or_output_is_refused(ctest_t *test) {
    trade_drain_kit *kit = valid_night();
    CHECK_EQ_U64(test, trade_drain_run(NULL, &kit->output), TRADE_DRAIN_ARG);
    CHECK_EQ_U64(test, trade_drain_run(&kit->input, NULL), TRADE_DRAIN_ARG);
}

static void t_a_table_without_rows_but_with_a_count_is_refused(ctest_t *test) {
    trade_drain_kit *kit = valid_night();
    kit->input.recipes = NULL;
    check_refused(test, kit);
    kit = valid_night();
    kit->input.sizes = NULL;
    check_refused(test, kit);
    kit = valid_night();
    kit->input.sold = NULL;
    check_refused(test, kit);
    kit = trade_drain_kit_reset();
    kit->input.recipes = NULL;
    kit->input.sizes = NULL;
    kit->input.sold = NULL;
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
}

static void t_recipes_up_to_512_are_taken_and_513_refused(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    for (uint32_t product = 1; product <= 512; product++) trade_drain_kit_part(trade_drain_kit_recipe(kit, product), GIN, POUR);
    trade_drain_kit_sold(kit, 512, 1000);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    CHECK_EQ_U64(test, kit->output.line_count, 1);
    kit->input.recipe_count = 513;
    kit->recipes[512] = (trade_drain_recipe){.product = 513};
    check_refused(test, kit);
}

static void t_sizes_up_to_256_are_taken_and_257_refused(ctest_t *test) {
    trade_drain_kit *kit = valid_night();
    kit->input.size_count = 0;
    for (uint32_t stock = 1; stock <= 256; stock++) trade_drain_kit_size(kit, stock + 20000, TRADE_DRAIN_UNIT_ML, BOTTLE);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    trade_drain_kit_size(kit, 30000, TRADE_DRAIN_UNIT_ML, BOTTLE);
    CHECK_EQ_U64(test, kit->input.size_count, 257);
    check_refused(test, kit);
}

static void t_sold_rows_up_to_256_are_taken_and_257_refused(ctest_t *test) {
    trade_drain_kit *kit = valid_night();
    for (uint32_t row = 1; row < 256; row++) trade_drain_kit_sold(kit, GIN_TONIC, 1000);
    CHECK_EQ_U64(test, kit->input.sold_count, 256);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    CHECK_EQ_I64(test, kit->output.lines[1].amount_milli, 257000);
    trade_drain_kit_sold(kit, GIN_TONIC, 1000);
    CHECK_EQ_U64(test, kit->input.sold_count, 257);
    check_refused(test, kit);
}

static void t_a_bad_recipe_is_refused(ctest_t *test) {
    trade_drain_kit *kit = valid_night();
    kit->recipes[0].product = 0;
    check_refused(test, kit);
    kit = valid_night();
    kit->recipes[0].count = 9;
    check_refused(test, kit);
    kit = valid_night();
    kit->recipes[0].parts[1].stock = 0;
    check_refused(test, kit);
    kit = valid_night();
    kit->recipes[0].parts[1].amount_milli = 0;
    check_refused(test, kit);
    kit = valid_night();
    kit->recipes[0].parts[1].amount_milli = INT32_MIN;
    check_refused(test, kit);
    kit = valid_night();
    kit->recipes[0].parts[1].stock = GIN;
    check_refused(test, kit);
}

static void t_a_second_recipe_of_one_product_is_refused(ctest_t *test) {
    trade_drain_kit *kit = valid_night();
    trade_drain_kit_part(trade_drain_kit_recipe(kit, SHOT), GIN, POUR);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    trade_drain_kit_part(trade_drain_kit_recipe(kit, GIN_TONIC), GIN, POUR);
    check_refused(test, kit);
}

static void t_a_bad_size_is_refused(ctest_t *test) {
    trade_drain_kit *kit = valid_night();
    kit->sizes[0].stock = 0;
    check_refused(test, kit);
    kit = valid_night();
    kit->sizes[0].unit = TRADE_DRAIN_UNIT_NONE;
    check_refused(test, kit);
    kit = valid_night();
    kit->sizes[0].unit = 3;
    check_refused(test, kit);
    kit = valid_night();
    kit->sizes[0].size_milli = 0;
    check_refused(test, kit);
    kit = valid_night();
    kit->sizes[0].size_milli = -1;
    check_refused(test, kit);
    kit = valid_night();
    trade_drain_kit_size(kit, GIN, TRADE_DRAIN_UNIT_PIECE, 1000);
    check_refused(test, kit);
}

static void t_a_sold_row_of_product_zero_is_refused(ctest_t *test) {
    trade_drain_kit *kit = valid_night();
    trade_drain_kit_sold(kit, 0, 1000);
    check_refused(test, kit);
}

static void t_the_smallest_valid_values_are_taken(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    trade_drain_kit_part(trade_drain_kit_recipe(kit, 1), 1, 1);
    trade_drain_kit_size(kit, 1, TRADE_DRAIN_UNIT_PIECE, 1);
    trade_drain_kit_sold(kit, 1, 1000);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    CHECK_EQ_I64(test, kit->output.lines[0].amount_milli, 1);
    CHECK_EQ_I64(test, kit->output.lines[0].whole, 1);
}

CTEST_SUITE("trade_drain_refuse",
    {"the_valid_night_runs", t_the_valid_night_runs},
    {"missing_input_or_output_is_refused", t_missing_input_or_output_is_refused},
    {"a_table_without_rows_but_with_a_count_is_refused", t_a_table_without_rows_but_with_a_count_is_refused},
    {"recipes_up_to_512_are_taken_and_513_refused", t_recipes_up_to_512_are_taken_and_513_refused},
    {"sizes_up_to_256_are_taken_and_257_refused", t_sizes_up_to_256_are_taken_and_257_refused},
    {"sold_rows_up_to_256_are_taken_and_257_refused", t_sold_rows_up_to_256_are_taken_and_257_refused},
    {"a_bad_recipe_is_refused", t_a_bad_recipe_is_refused},
    {"a_second_recipe_of_one_product_is_refused", t_a_second_recipe_of_one_product_is_refused},
    {"a_bad_size_is_refused", t_a_bad_size_is_refused},
    {"a_sold_row_of_product_zero_is_refused", t_a_sold_row_of_product_zero_is_refused},
    {"the_smallest_valid_values_are_taken", t_the_smallest_valid_values_are_taken})
