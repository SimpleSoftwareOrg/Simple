#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/recipes/trade_drain/tests/trade_drain_kit.h"

enum { GIN = 9001, TONIC = 9002, LIME = 9003, GIN_TONIC = 101, BOTTLE = 700000, LITRE = 1000000, POUR = 40000 };

static void put_line(trade_drain_output *output, uint32_t stock, int64_t amount_milli, int32_t size_milli) {
    trade_drain_line *line = &output->lines[output->line_count];
    *line = (trade_drain_line){.stock = stock, .amount_milli = amount_milli};
    line->sized = size_milli != 0;
    if (size_milli != 0) line->unit = TRADE_DRAIN_UNIT_ML;
    line->size_milli = size_milli;
    output->line_count++;
}

static void put_missing(trade_drain_output *output, uint32_t product, int64_t quantity_milli) {
    output->unrecipied[output->unrecipied_count] = (trade_drain_missing){.product = product, .quantity_milli = quantity_milli};
    output->unrecipied_count++;
}

static void check_unchanged(ctest_t *test, trade_drain_kit *kit, trade_drain_rc expected) {
    static trade_drain_output before;
    memcpy(&before, &kit->output, sizeof before);
    CHECK_EQ_U64(test, trade_drain_add(&kit->output, &kit->other), expected);
    CHECK(test, memcmp(&before, &kit->output, sizeof before) == 0);
}

static void t_adding_to_an_empty_output_copies(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    put_line(&kit->other, GIN, 800000, BOTTLE);
    put_missing(&kit->other, 7, 3000);
    CHECK_EQ_U64(test, trade_drain_add(&kit->output, &kit->other), TRADE_DRAIN_OK);
    CHECK_EQ_U64(test, kit->output.line_count, 1);
    CHECK_EQ_I64(test, kit->output.lines[0].amount_milli, 800000);
    CHECK_EQ_I64(test, kit->output.lines[0].whole, 1);
    CHECK_EQ_I64(test, kit->output.lines[0].rest_milli, 100000);
    CHECK_EQ_U64(test, kit->output.unrecipied_count, 1);
    CHECK_EQ_I64(test, kit->output.unrecipied[0].quantity_milli, 3000);
}

static void t_matching_stocks_sum_and_the_lines_stay_sorted(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    put_line(&kit->output, GIN, 1000, 0);
    put_line(&kit->output, LIME, 2000, 0);
    put_line(&kit->other, TONIC, 3000, 0);
    put_line(&kit->other, LIME, 4000, 0);
    CHECK_EQ_U64(test, trade_drain_add(&kit->output, &kit->other), TRADE_DRAIN_OK);
    CHECK_EQ_U64(test, kit->output.line_count, 3);
    CHECK_EQ_U64(test, kit->output.lines[0].stock, GIN);
    CHECK_EQ_U64(test, kit->output.lines[1].stock, TONIC);
    CHECK_EQ_U64(test, kit->output.lines[2].stock, LIME);
    CHECK_EQ_I64(test, kit->output.lines[0].amount_milli, 1000);
    CHECK_EQ_I64(test, kit->output.lines[1].amount_milli, 3000);
    CHECK_EQ_I64(test, kit->output.lines[2].amount_milli, 6000);
}

static void t_whole_and_rest_are_taken_again_after_the_sum(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    put_line(&kit->output, GIN, 400000, BOTTLE);
    put_line(&kit->other, GIN, 400000, BOTTLE);
    kit->output.lines[0].whole = 77;
    CHECK_EQ_U64(test, trade_drain_add(&kit->output, &kit->other), TRADE_DRAIN_OK);
    CHECK_EQ_I64(test, kit->output.lines[0].amount_milli, 800000);
    CHECK_EQ_I64(test, kit->output.lines[0].whole, 1);
    CHECK_EQ_I64(test, kit->output.lines[0].rest_milli, 100000);
}

static void t_the_later_size_wins(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    put_line(&kit->output, GIN, 1500000, BOTTLE);
    put_line(&kit->other, GIN, 500000, LITRE);
    CHECK_EQ_U64(test, trade_drain_add(&kit->output, &kit->other), TRADE_DRAIN_OK);
    CHECK_EQ_I64(test, kit->output.lines[0].size_milli, LITRE);
    CHECK_EQ_I64(test, kit->output.lines[0].whole, 2);
    CHECK_EQ_I64(test, kit->output.lines[0].rest_milli, 0);
}

static void t_an_unsized_later_line_keeps_the_earlier_size(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    put_line(&kit->output, GIN, 600000, BOTTLE);
    put_line(&kit->other, GIN, 200000, 0);
    CHECK_EQ_U64(test, trade_drain_add(&kit->output, &kit->other), TRADE_DRAIN_OK);
    CHECK(test, kit->output.lines[0].sized);
    CHECK_EQ_I64(test, kit->output.lines[0].size_milli, BOTTLE);
    CHECK_EQ_I64(test, kit->output.lines[0].whole, 1);
    CHECK_EQ_I64(test, kit->output.lines[0].rest_milli, 100000);
}

static void t_missing_products_merge_and_sum(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    put_missing(&kit->output, 5, 1000);
    put_missing(&kit->output, 9, 2000);
    put_missing(&kit->other, 6, 3000);
    put_missing(&kit->other, 9, -500);
    CHECK_EQ_U64(test, trade_drain_add(&kit->output, &kit->other), TRADE_DRAIN_OK);
    CHECK_EQ_U64(test, kit->output.unrecipied_count, 3);
    CHECK_EQ_U64(test, kit->output.unrecipied[0].product, 5);
    CHECK_EQ_U64(test, kit->output.unrecipied[1].product, 6);
    CHECK_EQ_U64(test, kit->output.unrecipied[2].product, 9);
    CHECK_EQ_I64(test, kit->output.unrecipied[2].quantity_milli, 1500);
}

static void t_adding_an_output_to_itself_doubles_it(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    put_line(&kit->output, GIN, 400000, BOTTLE);
    put_line(&kit->output, TONIC, 3000, 0);
    put_missing(&kit->output, 5, 1000);
    CHECK_EQ_U64(test, trade_drain_add(&kit->output, &kit->output), TRADE_DRAIN_OK);
    CHECK_EQ_U64(test, kit->output.line_count, 2);
    CHECK_EQ_I64(test, kit->output.lines[0].amount_milli, 800000);
    CHECK_EQ_I64(test, kit->output.lines[0].whole, 1);
    CHECK_EQ_I64(test, kit->output.lines[1].amount_milli, 6000);
    CHECK_EQ_I64(test, kit->output.unrecipied[0].quantity_milli, 2000);
}

static void t_two_nights_added_equal_one_run_over_both(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    trade_drain_recipe *recipe = trade_drain_kit_recipe(kit, GIN_TONIC);
    trade_drain_kit_part(recipe, GIN, POUR);
    trade_drain_kit_part(recipe, TONIC, 1000);
    trade_drain_kit_size(kit, GIN, TRADE_DRAIN_UNIT_ML, BOTTLE);
    trade_drain_kit_sold(kit, GIN_TONIC, 12000);
    trade_drain_kit_sold(kit, 7, 2000);
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    kit->other = kit->output;
    kit->sold[0].quantity_milli = 9000;
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    CHECK_EQ_U64(test, trade_drain_add(&kit->other, &kit->output), TRADE_DRAIN_OK);
    kit->sold[0].quantity_milli = 21000;
    kit->sold[1].quantity_milli = 4000;
    CHECK_EQ_U64(test, trade_drain_kit_run(kit), TRADE_DRAIN_OK);
    CHECK(test, trade_drain_kit_same(&kit->other, &kit->output));
}

static void t_a_sum_of_more_than_256_lines_is_full_and_changes_nothing(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    for (uint32_t stock = 1; stock <= 200; stock++) put_line(&kit->output, stock, 1000, 0);
    for (uint32_t stock = 1001; stock <= 1056; stock++) put_line(&kit->other, stock, 1000, 0);
    put_line(&kit->other, 1057, INT64_MAX, 0);
    put_line(&kit->output, 1057, 1, 0);
    check_unchanged(test, kit, TRADE_DRAIN_FULL);
    kit->other.line_count--;
    kit->output.line_count--;
    CHECK_EQ_U64(test, trade_drain_add(&kit->output, &kit->other), TRADE_DRAIN_OK);
    CHECK_EQ_U64(test, kit->output.line_count, 256);
    CHECK_EQ_U64(test, kit->output.lines[255].stock, 1056);
}

static void t_more_than_256_missing_products_is_full(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    for (uint32_t product = 1; product <= 200; product++) put_missing(&kit->output, product, 1000);
    for (uint32_t product = 1001; product <= 1057; product++) put_missing(&kit->other, product, 1000);
    check_unchanged(test, kit, TRADE_DRAIN_FULL);
    kit->other.unrecipied_count--;
    CHECK_EQ_U64(test, trade_drain_add(&kit->output, &kit->other), TRADE_DRAIN_OK);
    CHECK_EQ_U64(test, kit->output.unrecipied_count, 256);
}

static void t_sums_up_to_the_int64_limits_fit(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    put_line(&kit->output, GIN, INT64_MAX - 1, BOTTLE);
    put_line(&kit->output, TONIC, INT64_MIN + 1, BOTTLE);
    put_missing(&kit->output, 5, INT64_MAX - 1);
    put_line(&kit->other, GIN, 1, 0);
    put_line(&kit->other, TONIC, -1, 0);
    put_missing(&kit->other, 5, 1);
    CHECK_EQ_U64(test, trade_drain_add(&kit->output, &kit->other), TRADE_DRAIN_OK);
    CHECK_EQ_I64(test, kit->output.lines[0].amount_milli, INT64_MAX);
    CHECK_EQ_I64(test, kit->output.lines[0].whole, 13176245766935);
    CHECK_EQ_I64(test, kit->output.lines[0].rest_milli, 275807);
    CHECK_EQ_I64(test, kit->output.lines[1].amount_milli, INT64_MIN);
    CHECK_EQ_I64(test, kit->output.lines[1].whole, -13176245766936);
    CHECK_EQ_I64(test, kit->output.lines[1].rest_milli, 424192);
    CHECK_EQ_I64(test, kit->output.unrecipied[0].quantity_milli, INT64_MAX);
}

static void t_one_past_the_int64_limits_overflows_and_changes_nothing(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    put_line(&kit->output, GIN, INT64_MAX, BOTTLE);
    put_line(&kit->other, GIN, 1, 0);
    check_unchanged(test, kit, TRADE_DRAIN_OVERFLOW);
    kit->output.lines[0].amount_milli = INT64_MIN;
    kit->other.lines[0].amount_milli = -1;
    check_unchanged(test, kit, TRADE_DRAIN_OVERFLOW);
    kit = trade_drain_kit_reset();
    put_missing(&kit->output, 5, INT64_MIN);
    put_missing(&kit->other, 5, -1);
    check_unchanged(test, kit, TRADE_DRAIN_OVERFLOW);
}

static void t_a_bad_output_is_refused_and_changes_nothing(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    put_line(&kit->output, GIN, 1000, BOTTLE);
    put_line(&kit->other, TONIC, 1000, 0);
    CHECK_EQ_U64(test, trade_drain_add(NULL, &kit->other), TRADE_DRAIN_ARG);
    CHECK_EQ_U64(test, trade_drain_add(&kit->output, NULL), TRADE_DRAIN_ARG);
    kit->other.line_count = 257;
    check_unchanged(test, kit, TRADE_DRAIN_ARG);
    kit->other.line_count = 1;
    kit->other.unrecipied_count = 257;
    check_unchanged(test, kit, TRADE_DRAIN_ARG);
    kit->other.unrecipied_count = 0;
    kit->other.lines[0].stock = 0;
    check_unchanged(test, kit, TRADE_DRAIN_ARG);
    kit->other.lines[0].stock = TONIC;
    kit->output.lines[0].unit = TRADE_DRAIN_UNIT_NONE;
    check_unchanged(test, kit, TRADE_DRAIN_ARG);
    kit->output.lines[0].unit = 3;
    check_unchanged(test, kit, TRADE_DRAIN_ARG);
    kit->output.lines[0].unit = TRADE_DRAIN_UNIT_PIECE;
    kit->output.lines[0].size_milli = 0;
    check_unchanged(test, kit, TRADE_DRAIN_ARG);
}

static void t_an_unsized_line_with_a_unit_or_size_is_refused(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    put_line(&kit->output, GIN, 1000, 0);
    put_line(&kit->other, GIN, 1000, 0);
    CHECK_EQ_U64(test, trade_drain_add(&kit->output, &kit->other), TRADE_DRAIN_OK);
    kit->other.lines[0].unit = TRADE_DRAIN_UNIT_ML;
    check_unchanged(test, kit, TRADE_DRAIN_ARG);
    kit->other.lines[0].unit = TRADE_DRAIN_UNIT_NONE;
    kit->other.lines[0].size_milli = 1;
    check_unchanged(test, kit, TRADE_DRAIN_ARG);
}

static void t_unsorted_or_repeated_rows_are_refused(ctest_t *test) {
    trade_drain_kit *kit = trade_drain_kit_reset();
    put_line(&kit->other, TONIC, 1000, 0);
    put_line(&kit->other, GIN, 1000, 0);
    check_unchanged(test, kit, TRADE_DRAIN_ARG);
    kit->other.lines[1].stock = TONIC;
    check_unchanged(test, kit, TRADE_DRAIN_ARG);
    kit = trade_drain_kit_reset();
    put_missing(&kit->other, 9, 1000);
    put_missing(&kit->other, 9, 1000);
    check_unchanged(test, kit, TRADE_DRAIN_ARG);
    kit->other.unrecipied[0].product = 0;
    check_unchanged(test, kit, TRADE_DRAIN_ARG);
}

CTEST_SUITE("trade_drain_add",
    {"adding_to_an_empty_output_copies", t_adding_to_an_empty_output_copies},
    {"matching_stocks_sum_and_the_lines_stay_sorted", t_matching_stocks_sum_and_the_lines_stay_sorted},
    {"whole_and_rest_are_taken_again_after_the_sum", t_whole_and_rest_are_taken_again_after_the_sum},
    {"the_later_size_wins", t_the_later_size_wins},
    {"an_unsized_later_line_keeps_the_earlier_size", t_an_unsized_later_line_keeps_the_earlier_size},
    {"missing_products_merge_and_sum", t_missing_products_merge_and_sum},
    {"adding_an_output_to_itself_doubles_it", t_adding_an_output_to_itself_doubles_it},
    {"two_nights_added_equal_one_run_over_both", t_two_nights_added_equal_one_run_over_both},
    {"more_than_256_lines_is_full_and_changes_nothing", t_a_sum_of_more_than_256_lines_is_full_and_changes_nothing},
    {"more_than_256_missing_products_is_full", t_more_than_256_missing_products_is_full},
    {"sums_up_to_the_int64_limits_fit", t_sums_up_to_the_int64_limits_fit},
    {"one_past_the_int64_limits_overflows_and_changes_nothing", t_one_past_the_int64_limits_overflows_and_changes_nothing},
    {"a_bad_output_is_refused_and_changes_nothing", t_a_bad_output_is_refused_and_changes_nothing},
    {"an_unsized_line_with_a_unit_or_size_is_refused", t_an_unsized_line_with_a_unit_or_size_is_refused},
    {"unsorted_or_repeated_rows_are_refused", t_unsorted_or_repeated_rows_are_refused})
