#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/recipes/recipes_ask/tests/recipes_ask_bench.h"

static const recipes_part gin_tonic[] = {{BENCH_GIN, 40000}, {BENCH_TONIC, 100000}};
static const recipes_part lemonade[] = {{BENCH_LEMON, 1000}};
static const mix_sold_product night_sales[] = {{BENCH_GIN_TONIC, 20000, 13000}, {BENCH_LEMONADE, 3000, 1500}, {BENCH_ENTRY, 5000, 5000}};

static bool with_sales(void) {
    if (!recipes_ask_bench_reset()) return false;
    bench_recipe(BENCH_GIN_TONIC, 2, gin_tonic);
    bench_recipe(BENCH_LEMONADE, 1, lemonade);
    bench_night(BENCH_NIGHT, 3, night_sales);
    return bench_menu();
}

static void t_drain_shows_one_night_per_stock_category(ctest_t *test) {
    CHECK(test, with_sales());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_DRAIN, "{\"date\":\"2026-12-05\"}",
                                "Stock drained on the night of 2026-12-05:\n"
                                "Stock: Gin\n"
                                "- 201 | House gin: 800 ml, 1 bottle of 700 ml and 100 ml\n"
                                "Total Stock: Gin: 800 ml\n"
                                "Stock: Syrups & Mixers\n"
                                "- 305 | Tonic water: 2000 ml, 2 bottles of 1000 ml\n"
                                "- 410 | Lemon: 3 pieces, 0 packs of 24 pieces and 3 pieces\n"
                                "Total Stock: Syrups & Mixers: 2000 ml and 3 pieces\n"
                                "1 product was sold without a recipe and drained nothing here; see list_missing_recipes.\n"));
    CHECK_EQ_U64(test, recipes_ask_bench_outputs(), 1);
}

static void t_drain_adds_the_nights_of_a_range(ctest_t *test) {
    static const mix_sold_product refund[] = {{BENCH_GIN_TONIC, -1000, -650}};
    CHECK(test, with_sales());
    bench_night(BENCH_NIGHT + 2, 1, refund);
    CHECK(test, recipes_ask_bench_preset());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_DRAIN, "{\"from_date\":\"2026-12-04\",\"to_date\":\"2026-12-07\"}",
                                "Stock drained on the nights 2026-12-04 to 2026-12-07, 2 nights with sales:\n"
                                "Stock: Gin\n"
                                "- 201 | House gin: 760 ml, 1 bottle of 700 ml and 60 ml\n"
                                "Total Stock: Gin: 760 ml\n"
                                "Stock: Syrups & Mixers\n"
                                "- 305 | Tonic water: 1900 ml, 1 bottle of 1000 ml and 900 ml\n"
                                "- 410 | Lemon: 3 pieces, 0 packs of 24 pieces and 3 pieces\n"
                                "Total Stock: Syrups & Mixers: 1900 ml and 3 pieces\n"
                                "1 product was sold without a recipe and drained nothing here; see list_missing_recipes.\n"));
}

static void t_a_refund_drains_back(ctest_t *test) {
    static const mix_sold_product refund[] = {{BENCH_GIN_TONIC, -1500, -975}};
    CHECK(test, recipes_ask_bench_reset());
    bench_recipe(BENCH_GIN_TONIC, 2, gin_tonic);
    bench_night(BENCH_NIGHT, 1, refund);
    CHECK(test, bench_menu());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_DRAIN, "{\"date\":\"2026-12-05\"}",
                                "Stock drained on the night of 2026-12-05:\n"
                                "Stock: Gin\n"
                                "- 201 | House gin: -60 ml, -1 bottle of 700 ml and 640 ml\n"
                                "Total Stock: Gin: -60 ml\n"
                                "Stock: Syrups & Mixers\n"
                                "- 305 | Tonic water: -150 ml, -1 bottle of 1000 ml and 850 ml\n"
                                "Total Stock: Syrups & Mixers: -150 ml\n"));
}

static void t_stock_without_a_size_or_category_is_flagged(ctest_t *test) {
    static const recipes_part odd[] = {{450, 2500}, {999, 1000}};
    static const mix_sold_product sold[] = {{BENCH_GIN_TONIC, 2000, 1300}};
    CHECK(test, recipes_ask_bench_reset());
    bench_item(450, BENCH_GROUP_MIXERS, "Mint");
    bench_recipe(BENCH_GIN_TONIC, 2, odd);
    bench_night(BENCH_NIGHT, 1, sold);
    CHECK(test, bench_menu());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_DRAIN, "{\"date\":\"2026-12-05\"}",
                                "Stock drained on the night of 2026-12-05:\n"
                                "Stock: Syrups & Mixers\n"
                                "- 450 | Mint: 5, no size yet\n"
                                "Total Stock: Syrups & Mixers: 5 without a size\n"
                                "Not in a Stock: category\n"
                                "- 999 | (no name): 2, no size yet\n"
                                "Total Not in a Stock: category: 2 without a size\n"));
}

static void t_nights_without_sales_say_so(ctest_t *test) {
    CHECK(test, with_sales());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_DRAIN, "{\"date\":\"2026-12-06\"}",
                                "Stock drained on the night of 2026-12-06: no sales are kept for it.\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_MISSING, "{\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\"}",
                                "Sold without a recipe on the nights 2026-11-01 to 2026-11-30, 0 nights with sales.\n"));
}

static void t_missing_lists_the_products_without_a_recipe(ctest_t *test) {
    CHECK(test, with_sales());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_MISSING, "{\"date\":\"2026-12-05\"}",
                                "Sold without a recipe on the night of 2026-12-05:\n- 118 | Entry 10 | Door: 5 sold\n"));
    bench_recipe(BENCH_ENTRY, 0, NULL);
    CHECK(test, recipes_ask_bench_preset());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_MISSING, "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-05\"}",
                                "Sold without a recipe on the nights 2026-12-05 to 2026-12-05, 1 night with sales:\n"
                                "Every product sold has a recipe.\n"));
}

static void beer_sales(void) {
    static const mix_sold_product sold[] = {{BENCH_BEER, 30000, 9000}, {BENCH_ENTRY, 5000, 5000}};
    bench_item(BENCH_BEER, BENCH_GROUP_DRINKS, "Beer 0.33");
    bench_article(BENCH_BEER, 24000);
    bench_night(BENCH_NIGHT, 2, sold);
}

static void t_a_product_its_own_article_restocks_drains_itself(ctest_t *test) {
    CHECK(test, recipes_ask_bench_reset());
    beer_sales();
    CHECK(test, bench_menu());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_DRAIN, "{\"date\":\"2026-12-05\"}",
                                "Stock drained on the night of 2026-12-05:\n"
                                "Not in a Stock: category\n"
                                "- 119 | Beer 0.33: 30 pieces, 1 pack of 24 pieces and 6 pieces\n"
                                "Total Not in a Stock: category: 30 pieces\n"
                                "1 product was sold without a recipe and drained nothing here; see list_missing_recipes.\n"));
}

static void t_missing_lists_what_has_neither_a_recipe_nor_an_article(ctest_t *test) {
    CHECK(test, recipes_ask_bench_reset());
    beer_sales();
    CHECK(test, bench_menu());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_MISSING, "{\"date\":\"2026-12-05\"}",
                                "Sold without a recipe on the night of 2026-12-05:\n- 118 | Entry 10 | Door: 5 sold\n"
                                "Left out: products a supplier article restocks by the piece; one sold is one drained, see get_stock_drain.\n"));
    bench_recipe(BENCH_ENTRY, 0, NULL);
    CHECK(test, recipes_ask_bench_preset());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_MISSING, "{\"date\":\"2026-12-05\"}",
                                "Sold without a recipe on the night of 2026-12-05:\n"
                                "Every product sold has a recipe or a supplier article of its own.\n"
                                "Left out: products a supplier article restocks by the piece; one sold is one drained, see get_stock_drain.\n"));
}

static void t_a_recipe_part_may_be_a_supplier_article(ctest_t *test) {
    static const recipes_part spritz[] = {{1000000001, 90000}, {BENCH_BEER, 400}};
    CHECK(test, recipes_ask_bench_reset());
    beer_sales();
    bench_article(1000000001, 750000);
    bench_recipe(BENCH_ENTRY, 2, spritz);
    CHECK(test, bench_menu());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_DRAIN, "{\"date\":\"2026-12-05\"}",
                                "Stock drained on the night of 2026-12-05:\n"
                                "Not in a Stock: category\n"
                                "- 119 | Beer 0.33: 32 pieces, 1 pack of 24 pieces and 8 pieces\n"
                                "- 1000000001 | supplier article W-75: 450 ml, 0 bottles of 750 ml and 450 ml\n"
                                "Total Not in a Stock: category: 450 ml and 32 pieces\n"));
}

static void t_the_nights_are_checked(ctest_t *test) {
    CHECK(test, with_sales());
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_DRAIN, "{}", "date, or from_date and to_date, is required\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_DRAIN, "{\"date\":\"2026-12-05\",\"to_date\":\"2026-12-06\"}",
                                 "give date, or from_date and to_date, not both\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_DRAIN, "{\"from_date\":\"2026-12-05\"}", "to_date is required with from_date\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_MISSING, "{\"to_date\":\"2026-12-05\"}", "from_date is required with to_date\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_DRAIN, "{\"date\":\"05.12.2026\"}", "date must be a day such as 2026-12-05\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_DRAIN, "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-04\"}",
                                             "to_date must not be before from_date\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_MISSING, "{\"from_date\":\"2025-10-31\",\"to_date\":\"2026-12-05\"}",
                                 "from_date to to_date spans at most 400 nights\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_DRAIN, "{\"date\":\"2026-12-05\",\"night\":1}", "unknown argument: night.\n"));
}

static void t_a_range_of_400_nights_is_taken(ctest_t *test) {
    CHECK(test, with_sales());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_MISSING, "{\"from_date\":\"2025-11-01\",\"to_date\":\"2026-12-05\"}",
                                "Sold without a recipe on the nights 2025-11-01 to 2026-12-05, 1 night with sales:\n"
                                "- 118 | Entry 10 | Door: 5 sold\n"));
}

static void t_nights_older_than_the_ring_are_refused(ctest_t *test) {
    CHECK(test, with_sales());
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_DRAIN, "{\"date\":\"2025-10-31\"}",
                                 "date must be on or after 2025-11-01: only the last 400 nights of sales are kept\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_MISSING, "{\"from_date\":\"2025-10-01\",\"to_date\":\"2025-11-15\"}",
                                 "from_date must be on or after 2025-11-01: only the last 400 nights of sales are kept\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_DRAIN, "{\"date\":\"2025-11-01\"}",
                                "Stock drained on the night of 2025-11-01: no sales are kept for it.\n"));
}

static void t_too_many_stock_items_fail(ctest_t *test) {
    static mix_sold_product sold[33];
    recipes_part parts[RECIPES_PARTS_MAX];
    CHECK(test, recipes_ask_bench_reset());
    for (uint32_t product = 1; product <= 33u; product++) {
        for (uint32_t part = 0; part < RECIPES_PARTS_MAX; part++) parts[part] = (recipes_part){2000u + product * 8u + part, 1000};
        bench_recipe(product, RECIPES_PARTS_MAX, parts);
        sold[product - 1u] = (mix_sold_product){.pos_id = product, .quantity_milli = 1000, .cents = 100};
    }
    bench_night(BENCH_NIGHT, 33, sold);
    CHECK(test, bench_menu());
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_DRAIN, "{\"date\":\"2026-12-05\"}",
                                 "Failed: these nights name more than 256 stock items or products; ask for fewer nights.\n"));
}

static void t_the_old_night_names_are_still_read(ctest_t *test) {
    CHECK(test, with_sales());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_MISSING, "{\"from\":\"2025-11-01\",\"to\":\"2026-12-05\"}",
                                "Sold without a recipe on the nights 2025-11-01 to 2026-12-05, 1 night with sales:\n"
                                "- 118 | Entry 10 | Door: 5 sold\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_DRAIN, "{\"from_date\":\"2026-12-05\",\"from\":\"2026-12-05\"}",
                                 "give from_date or from, not both\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_DRAIN, "{\"from\":\"2026-12-05\",\"to_date\":\"2026-12-05\",\"to\":\"2026-12-05\"}",
                                 "give to_date or to, not both\n"));
}

static bool sold_products(uint16_t count) {
    static mix_sold_product lines[MIX_SOLD_MAX];
    if (!recipes_ask_bench_reset()) return false;
    bench_recipe(BENCH_GIN_TONIC, 2, gin_tonic);
    for (uint16_t index = 0; index < count; index++) lines[index] = (mix_sold_product){5000u + index, 1000, 100};
    lines[0] = night_sales[0];
    bench_night(BENCH_NIGHT, count, lines);
    return bench_menu();
}

static bool says(uint16_t tool, const char *part) {
    bool is_error = true;
    const char *reply = recipes_ask_bench_ask(tool, "{\"date\":\"2026-12-05\"}") == EVTEST_OK ? recipes_ask_bench_reply(&is_error) : NULL;
    return reply != NULL && !is_error && strstr(reply, part) != NULL;
}

static void t_a_night_with_the_most_products_misses_the_others(ctest_t *test) {
    static const char missing[] = "1 night sold 256 products or more; products past the 256th, if any, are missing here.\n";
    CHECK(test, sold_products(MIX_SOLD_MAX - 1));
    CHECK(test, says(RECIPES_TOOL_DRAIN, "House gin: 800 ml") && !says(RECIPES_TOOL_DRAIN, missing) && !says(RECIPES_TOOL_MISSING, missing));
    CHECK(test, sold_products(MIX_SOLD_MAX));
    CHECK(test, says(RECIPES_TOOL_DRAIN, missing) && says(RECIPES_TOOL_MISSING, missing));
}

CTEST_SUITE("recipes_ask_sold", {"drain_shows_one_night_per_stock_category", t_drain_shows_one_night_per_stock_category},
            {"drain_adds_the_nights_of_a_range", t_drain_adds_the_nights_of_a_range},
            {"a_refund_drains_back", t_a_refund_drains_back},
            {"stock_without_a_size_or_category_is_flagged", t_stock_without_a_size_or_category_is_flagged},
            {"nights_without_sales_say_so", t_nights_without_sales_say_so},
            {"missing_lists_the_products_without_a_recipe", t_missing_lists_the_products_without_a_recipe},
            {"the_nights_are_checked", t_the_nights_are_checked},
            {"a_range_of_400_nights_is_taken", t_a_range_of_400_nights_is_taken},
            {"nights_older_than_the_ring_are_refused", t_nights_older_than_the_ring_are_refused},
            {"too_many_stock_items_fail", t_too_many_stock_items_fail},
            {"a_product_its_own_article_restocks_drains_itself", t_a_product_its_own_article_restocks_drains_itself},
            {"missing_lists_what_has_neither_a_recipe_nor_an_article", t_missing_lists_what_has_neither_a_recipe_nor_an_article},
            {"a_recipe_part_may_be_a_supplier_article", t_a_recipe_part_may_be_a_supplier_article},
            {"a_night_with_the_most_products_misses_the_others", t_a_night_with_the_most_products_misses_the_others},
            {"the_old_night_names_are_still_read", t_the_old_night_names_are_still_read})
