#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/supply/supply_keep/tests/supply_keep_kit.h"
#include "systems/trade/supply/supply_report/tests/supply_report_bench.h"

static const char one_night[] = "{\"date\":\"2027-01-02\"}";
static const char three_nights[] = "{\"from_date\":\"2027-01-01\",\"to_date\":\"2027-01-05\"}";

static void drink_night(int32_t night) {
    report_bench_drain(night, REPORT_BENCH_GIN, SUPPLY_UNIT_ML, 1000000);
    report_bench_drain(night, REPORT_BENCH_TONIC, SUPPLY_UNIT_PIECE, 20000);
}

static void two_nights(void) {
    report_bench_reset();
    report_bench_bar();
    report_bench_price(0, 0, REPORT_BENCH_NIGHT + 1, 1400);
    drink_night(REPORT_BENCH_NIGHT);
    drink_night(REPORT_BENCH_NIGHT + 1);
}

static void t_one_night_costs_each_stock_item_at_its_price(ctest_t *test) {
    two_nights();
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_RESTOCK, one_night,
                                       "Restock cost on the night of 2027-01-02:\n"
                                       "- stock 201 | House gin 0.7: 1000 ml, 17.86 EUR net, 21.43 EUR with VAT (B-07 of First Drinks Ltd)\n"
                                       "- stock 202 | Tonic crate: 20 pieces, not costed: no price on or before the night\n"
                                       "Total: 17.86 EUR net, 21.43 EUR with VAT; 1 stock item not fully costed.\n"));
}

static void t_each_night_takes_the_price_effective_on_it(ctest_t *test) {
    two_nights();
    report_bench_price(0, 1, REPORT_BENCH_NIGHT, 960);
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_RESTOCK, three_nights,
                                       "Restock cost on the nights 2027-01-01 to 2027-01-05, 2 nights with sales:\n"
                                       "- stock 201 | House gin 0.7: 2000 ml, 37.86 EUR net, 45.43 EUR with VAT (B-07 of First Drinks Ltd)\n"
                                       "- stock 202 | Tonic crate: 40 pieces, 16.00 EUR net, 19.20 EUR with VAT (T-24 of First Drinks Ltd)\n"
                                       "Total: 53.86 EUR net, 64.63 EUR with VAT.\n"));
}

static void t_a_price_that_left_is_said_and_no_other_article_stands_in(ctest_t *test) {
    const report_bench_article other = {.code = "G-1", .name = "Other gin", .stock = REPORT_BENCH_GIN, .unit = SUPPLY_UNIT_ML, .pack_milli = 700000};
    two_nights();
    report_bench_supplier("175000002", "Second Drinks Ltd");
    report_bench_article_add(1, &other);
    report_bench_price(1, 0, REPORT_BENCH_NIGHT, 100);
    supply_article *gin = &report_bench_supply()->suppliers[0].articles[0];
    gin->price_count = 1;
    gin->prices_left = 1;
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_RESTOCK, one_night,
                                       "Restock cost on the night of 2027-01-02:\n"
                                       "- stock 201 | House gin 0.7: 1000 ml, not costed: price no longer kept\n"
                                       "- stock 202 | Tonic crate: 20 pieces, not costed: no price on or before the night\n"
                                       "Total: 0.00 EUR net, 0.00 EUR with VAT; 2 stock items not fully costed.\n"));
}

static void t_a_night_before_the_first_price_goes_to_the_next_supplier(ctest_t *test) {
    const report_bench_article other = {.code = "G-1", .name = "Other gin", .stock = REPORT_BENCH_GIN, .unit = SUPPLY_UNIT_ML, .pack_milli = 700000};
    supply_keep_kit_reset();
    kit_supplier("175000001", "First Drinks Ltd");
    kit_article_set(&(kit_article){.eik = "175000001", .code = "B-07", .unit = SUPPLY_UNIT_ML, .pack_milli = 700000});
    for (int32_t day = 1; day <= SUPPLY_KEEP_PRICES + 1; day++) {
        kit_prices("175000001", REPORT_BENCH_NIGHT + day, &(kit_row){.code = "B-07", .cents = 1400, .vat_permille = 200}, 1);
    }
    report_bench_reset();
    *report_bench_supply() = *kit_book();
    report_bench_supply()->suppliers[0].articles[0].stock = REPORT_BENCH_GIN;
    report_bench_supplier("175000002", "Second Drinks Ltd");
    report_bench_article_add(1, &other);
    report_bench_price(1, 0, REPORT_BENCH_NIGHT, 700);
    report_bench_drain(REPORT_BENCH_NIGHT, REPORT_BENCH_GIN, SUPPLY_UNIT_ML, 1400000);
    report_bench_drain(REPORT_BENCH_NIGHT + 1, REPORT_BENCH_GIN, SUPPLY_UNIT_ML, 1400000);
    CHECK(test, strstr(report_bench_ask(SUPPLY_TOOL_RESTOCK, one_night)->text, "Total: 14.00 EUR net, 16.80 EUR with VAT.\n") != NULL);
    CHECK(test, strstr(report_bench_ask(SUPPLY_TOOL_RESTOCK, "{\"date\":\"2027-01-03\"}")->text, "price no longer kept\n") != NULL);
}

static void t_a_night_without_sales_says_so(ctest_t *test) {
    report_bench_reset();
    report_bench_bar();
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_RESTOCK, one_night, "Restock cost on the night of 2027-01-02: no sales are kept for it.\n"));
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_RESTOCK, three_nights,
                                       "Restock cost on the nights 2027-01-01 to 2027-01-05, 0 nights with sales.\n"));
}

static void t_items_without_article_or_too_large_stay_uncosted(ctest_t *test) {
    report_bench_reset();
    report_bench_bar();
    report_bench_drain(REPORT_BENCH_NIGHT, REPORT_BENCH_GIN, SUPPLY_UNIT_ML, 100000000000);
    report_bench_drain(REPORT_BENCH_NIGHT, REPORT_BENCH_TONIC, SUPPLY_UNIT_PIECE, 2000000000);
    report_bench_drain(REPORT_BENCH_NIGHT, REPORT_BENCH_LEMON, 0, 2000);
    report_bench_price(0, 0, REPORT_BENCH_NIGHT, 100000000);
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_RESTOCK, one_night,
                                       "Restock cost on the night of 2027-01-02:\n"
                                       "- stock 201 | House gin 0.7: 100000000 ml, not costed: too large to cost\n"
                                       "- stock 202 | Tonic crate: 2000000 pieces, not costed: no price on or before the night\n"
                                       "- stock 402 (no supplier article: add one with set_article to see its name and price): 2 (no unit), not costed\n"
                                       "Total: 0.00 EUR net, 0.00 EUR with VAT; 3 stock items not fully costed.\n"));
}

static void t_an_article_of_another_unit_does_not_restock(ctest_t *test) {
    two_nights();
    report_bench_supply()->suppliers[0].articles[0].unit = SUPPLY_UNIT_PIECE;
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_RESTOCK, one_night,
                                       "Restock cost on the night of 2027-01-02:\n"
                                       "- stock 201 | House gin 0.7: 1000 ml, not costed: no supplier article in its unit restocks it\n"
                                       "- stock 202 | Tonic crate: 20 pieces, not costed: no price on or before the night\n"
                                       "Total: 0.00 EUR net, 0.00 EUR with VAT; 2 stock items not fully costed.\n"));
}

static void t_older_and_incomplete_nights_are_noted(ctest_t *test) {
    two_nights();
    report_bench_nights()->nights[1].flags = RECIPES_DRAINED_PARTIAL;
    for (int32_t night = 2; night < SUPPLY_NIGHTS; night++) (void)report_bench_night(REPORT_BENCH_NIGHT + 10 + night, 0, 0);
    report_bench_nights()->nights[0].night = REPORT_BENCH_NIGHT + 9;
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_RESTOCK, three_nights,
                                       "Restock cost on the nights 2027-01-01 to 2027-01-05, 1 night with sales:\n"
                                       "- stock 201 | House gin 0.7: 1000 ml, 20.00 EUR net, 24.00 EUR with VAT (B-07 of First Drinks Ltd)\n"
                                       "- stock 202 | Tonic crate: 20 pieces, not costed: no price on or before the night\n"
                                       "Total: 20.00 EUR net, 24.00 EUR with VAT; 1 stock item not fully costed.\n"
                                       "2 nights not counted: older than the 256 nights with sales that are kept.\n"
                                       "1 night with stock lines left out (too many products or too large amounts).\n"));
}

static void t_the_span_is_checked(ctest_t *test) {
    report_bench_reset();
    CHECK(test, report_bench_refused_is(SUPPLY_TOOL_RESTOCK, "{}", "date, or from_date and to_date, is required\n"));
    CHECK(test, report_bench_refused_is(SUPPLY_TOOL_RESTOCK, "{\"date\":\"2027-01-02\",\"from_date\":\"2027-01-01\"}",
                                        "give date, or from_date and to_date, not both\n"));
    CHECK(test, report_bench_refused_is(SUPPLY_TOOL_RESTOCK, "{\"from_date\":\"2027-01-03\",\"to_date\":\"2027-01-01\"}",
                                        "to_date must not be before from_date\n"));
    CHECK(test, report_bench_refused_is(SUPPLY_TOOL_RESTOCK, "{\"to_date\":\"2027-01-01\"}", "from_date is required with to_date\n"));
    CHECK(test, report_bench_refused_is(SUPPLY_TOOL_RESTOCK, "{\"date\":\"tomorrow\"}", "date must be a day such as 2026-12-05\n"));
    CHECK(test, report_bench_refused_is(SUPPLY_TOOL_RESTOCK, "{\"from_date\":\"2027-01-01\",\"to_date\":\"2027-03-30\"}",
                                        "from_date to to_date spans at most 62 nights\n"));
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_RESTOCK, "{\"from_date\":\"2027-01-01\",\"to_date\":\"2027-03-03\"}",
                                       "Restock cost on the nights 2027-01-01 to 2027-03-03, 0 nights with sales.\n"));
}

static void t_the_old_date_names_are_still_read(ctest_t *test) {
    static const char span_of_none[] = "Restock cost on the nights 2027-01-01 to 2027-03-03, 0 nights with sales.\n";
    report_bench_reset();
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_RESTOCK, "{\"from\":\"2027-01-01\",\"to\":\"2027-03-03\"}", span_of_none));
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_RESTOCK, "{\"from\":\"2027-01-01\",\"to_date\":\"2027-03-03\"}", span_of_none));
    CHECK(test, report_bench_refused_is(SUPPLY_TOOL_RESTOCK, "{\"from_date\":\"2027-01-01\",\"from\":\"2027-01-01\"}",
                                        "give from_date or from, not both\n"));
    CHECK(test, report_bench_refused_is(SUPPLY_TOOL_RESTOCK,
                                        "{\"from_date\":\"2027-01-01\",\"to_date\":\"2027-01-05\",\"to\":\"2027-01-05\"}",
                                        "give to_date or to, not both\n"));
    CHECK(test, report_bench_refused_is(SUPPLY_TOOL_RESTOCK, "{\"from\":\"soon\",\"to\":\"2027-01-05\"}",
                                        "from_date must be a day such as 2026-12-01\n"));
}

static void t_other_tools_and_broken_calls(ctest_t *test) {
    report_bench_reset();
    CHECK(test, report_bench_silent(SUPPLY_TOOL_RESTOCK - 1, "{}"));
    CHECK(test, report_bench_silent(SUPPLY_TOOL_ORDER + 1, "{}"));
    CHECK(test, report_bench_refused_is(SUPPLY_TOOL_RESTOCK, "[1]", "Failed: the recipes, sales or supplier prices are not available.\n"));
    report_bench_read_count(2);
    CHECK(test, report_bench_refused_is(SUPPLY_TOOL_RESTOCK, "{}", "Failed: the recipes, sales or supplier prices are not available.\n"));
}

static void t_a_worker_is_refused(ctest_t *test) {
    report_bench_reset();
    CHECK(test, !report_bench_silent(SUPPLY_TOOL_RESTOCK, "{}"));
    for (uint8_t caller = 4; caller <= 5; caller++) {
        CHECK(test, report_bench_silent_as(caller, SUPPLY_TOOL_RESTOCK, "{}"));
    }
}

CTEST_SUITE("supply_report_restock",
            {"one_night_costs_each_stock_item_at_its_price", t_one_night_costs_each_stock_item_at_its_price},
            {"each_night_takes_the_price_effective_on_it", t_each_night_takes_the_price_effective_on_it},
            {"a_price_that_left_is_said_and_no_other_article_stands_in", t_a_price_that_left_is_said_and_no_other_article_stands_in},
            {"a_night_before_the_first_price_goes_to_the_next_supplier", t_a_night_before_the_first_price_goes_to_the_next_supplier},
            {"a_night_without_sales_says_so", t_a_night_without_sales_says_so},
            {"items_without_article_or_too_large_stay_uncosted", t_items_without_article_or_too_large_stay_uncosted},
            {"an_article_of_another_unit_does_not_restock", t_an_article_of_another_unit_does_not_restock},
            {"older_and_incomplete_nights_are_noted", t_older_and_incomplete_nights_are_noted},
            {"the_span_is_checked", t_the_span_is_checked},
            {"the_old_date_names_are_still_read", t_the_old_date_names_are_still_read},
            {"other_tools_and_broken_calls", t_other_tools_and_broken_calls},
            {"a_worker_is_refused", t_a_worker_is_refused})
