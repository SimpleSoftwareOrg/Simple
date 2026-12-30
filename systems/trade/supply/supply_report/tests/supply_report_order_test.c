#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/supply/supply_report/tests/supply_report_bench.h"

static const char week[] = "{\"supplier\":\"175000001\",\"from_date\":\"2027-01-01\",\"to_date\":\"2027-01-07\"}";

static void two_nights(void) {
    report_bench_reset();
    report_bench_bar();
    report_bench_price(0, 0, REPORT_BENCH_NIGHT + 1, 1400);
    for (int32_t night = REPORT_BENCH_NIGHT; night <= REPORT_BENCH_NIGHT + 1; night++) {
        report_bench_drain(night, REPORT_BENCH_GIN, SUPPLY_UNIT_ML, 1000000);
        report_bench_drain(night, REPORT_BENCH_TONIC, SUPPLY_UNIT_PIECE, 20000);
    }
}

static void t_whole_packs_cover_the_drained_amount(ctest_t *test) {
    two_nights();
    report_bench_price(0, 1, REPORT_BENCH_NIGHT + 5, 960);
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_ORDER, week,
                                "Restock order from First Drinks Ltd on the nights 2027-01-01 to 2027-01-07, 2 nights with sales:\n"
                                "- B-07 | House gin 0.7: 3 packs of 700 ml for 2000 ml drained, 42.00 EUR net (14.00 EUR a pack)\n"
                                "- T-24 | Tonic crate: 2 packs of 24 pieces for 40 pieces drained, 19.20 EUR net (9.60 EUR a pack)\n"
                                "Total: 61.20 EUR net, 73.44 EUR with VAT.\n"));
}

static void t_an_unpriced_article_is_listed_and_counted(ctest_t *test) {
    two_nights();
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_ORDER, week,
                                "Restock order from First Drinks Ltd on the nights 2027-01-01 to 2027-01-07, 2 nights with sales:\n"
                                "- B-07 | House gin 0.7: 3 packs of 700 ml for 2000 ml drained, 42.00 EUR net (14.00 EUR a pack)\n"
                                "- T-24 | Tonic crate: 2 packs of 24 pieces for 40 pieces drained, no price on or before the last night\n"
                                "Total: 42.00 EUR net, 50.40 EUR with VAT; 1 article without a price.\n"));
}

static void t_a_price_that_left_is_said(ctest_t *test) {
    two_nights();
    supply_article *gin = &report_bench_supply()->suppliers[0].articles[0];
    gin->prices[0].effective = REPORT_BENCH_NIGHT + 30;
    gin->price_count = 1;
    gin->prices_left = 1;
    CHECK(test, strstr(report_bench_ask(SUPPLY_TOOL_ORDER, week)->text,
                       "for 2000 ml drained, its price of the last night is no longer kept\n") != NULL);
}

static void t_only_the_first_article_of_a_stock_item_is_ordered(ctest_t *test) {
    report_bench_article big = {.code = "B-10", .name = "House gin 1.0", .stock = REPORT_BENCH_GIN, .unit = SUPPLY_UNIT_ML,
                                .pack_milli = 1000000};
    two_nights();
    report_bench_article_add(0, &big);
    report_bench_supply()->suppliers[0].articles[1].stock = 0;
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_ORDER, week,
                                "Restock order from First Drinks Ltd on the nights 2027-01-01 to 2027-01-07, 2 nights with sales:\n"
                                "- B-07 | House gin 0.7: 3 packs of 700 ml for 2000 ml drained, 42.00 EUR net (14.00 EUR a pack)\n"
                                "Total: 42.00 EUR net, 50.40 EUR with VAT.\n"));
}

static void t_a_supplier_with_nothing_drained_has_nothing_to_order(ctest_t *test) {
    report_bench_reset();
    report_bench_bar();
    CHECK(test, report_bench_answer_is(SUPPLY_TOOL_ORDER, week,
                                "Restock order from First Drinks Ltd on the nights 2027-01-01 to 2027-01-07, 0 nights with sales.\n"
                                "Nothing to order: no drained stock item is restocked by this supplier's articles.\n"));
}

static void t_the_supplier_and_span_are_checked(ctest_t *test) {
    report_bench_reset();
    report_bench_bar();
    CHECK(test, report_bench_refused_is(SUPPLY_TOOL_ORDER, "{\"from_date\":\"2027-01-01\",\"to_date\":\"2027-01-03\"}",
                                 "supplier is required: the supplier's EIK\n"));
    CHECK(test, report_bench_refused_is(SUPPLY_TOOL_ORDER, "{\"from\":\"2027-01-01\",\"to\":\"2027-01-03\"}",
                                 "supplier is required: the supplier's EIK\n"));
    CHECK(test, report_bench_refused_is(SUPPLY_TOOL_ORDER,
                                 "{\"supplier\":\"175000001\",\"from\":\"2027-01-01\",\"from_date\":\"2027-01-01\"}",
                                 "give from_date or from, not both\n"));
    CHECK(test, report_bench_refused_is(SUPPLY_TOOL_ORDER, "{\"supplier\":\"175000009\",\"from_date\":\"2027-01-01\",\"to_date\":\"2027-01-03\"}",
                                 "supplier is not a kept supplier; see list_suppliers.\n"));
    CHECK(test, report_bench_refused_is(SUPPLY_TOOL_ORDER, "{\"supplier\":\"17500000A\",\"from_date\":\"2027-01-01\",\"to_date\":\"2027-01-03\"}",
                                 "supplier must be an EIK of 9 or 13 digits.\n"));
    CHECK(test, report_bench_refused_is(SUPPLY_TOOL_ORDER, "{\"supplier\":\"175000001\",\"date\":\"2027-01-01\"}", "unknown argument: date.\n"));
    CHECK(test, report_bench_refused_is(SUPPLY_TOOL_ORDER, "{\"supplier\":\"175000001\"}", "from_date and to_date are required: the first and last night\n"));
}

CTEST_SUITE("supply_report_order", {"whole_packs_cover_the_drained_amount", t_whole_packs_cover_the_drained_amount},
            {"an_unpriced_article_is_listed_and_counted", t_an_unpriced_article_is_listed_and_counted},
            {"a_price_that_left_is_said", t_a_price_that_left_is_said},
            {"only_the_first_article_of_a_stock_item_is_ordered", t_only_the_first_article_of_a_stock_item_is_ordered},
            {"a_supplier_with_nothing_drained_has_nothing_to_order", t_a_supplier_with_nothing_drained_has_nothing_to_order},
            {"the_supplier_and_span_are_checked", t_the_supplier_and_span_are_checked})
