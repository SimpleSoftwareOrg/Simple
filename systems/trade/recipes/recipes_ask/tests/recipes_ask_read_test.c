#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "systems/trade/recipes/recipes_ask/tests/recipes_ask_bench.h"

static const char menu_listed[] =
    "101 | Gin tonic | Long drinks | no recipe\n"
    "102 | Lemonade | Long drinks | no recipe\n"
    "118 | Entry 10 | Door | no recipe\n"
    "201 | House gin | Stock: Gin | stock item, bottle 700 ml\n"
    "305 | Tonic water | Stock: Syrups & Mixers | stock item, bottle 1000 ml\n"
    "410 | Lemon | Stock: Syrups & Mixers | stock item, pack 24 pieces\n";

static bool with_recipes(void) {
    static const recipes_part gin_tonic[] = {{BENCH_GIN, 40000}, {BENCH_TONIC, 100000}, {BENCH_LEMON, 500}};
    if (!recipes_ask_bench_reset()) return false;
    bench_recipe(BENCH_GIN_TONIC, 3, gin_tonic);
    bench_recipe(BENCH_ENTRY, 0, NULL);
    return bench_menu();
}

static void t_the_list_shows_every_product_in_id_order(ctest_t *test) {
    CHECK(test, recipes_ask_bench_reset() && bench_menu());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_LIST, "{}", menu_listed));
    CHECK_EQ_U64(test, recipes_ask_bench_outputs(), 1);
}

static void t_the_list_shows_recipes_and_products_without_stock(ctest_t *test) {
    CHECK(test, with_recipes());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_LIST, "{\"category\":\"Long drinks\"}",
                                "101 | Gin tonic | Long drinks | 40 ml House gin (201); 100 ml Tonic water (305); 0.5 pieces Lemon (410)\n"
                                "102 | Lemonade | Long drinks | no recipe\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_LIST, "{\"category\":4}", "118 | Entry 10 | Door | uses no stock\n"));
}

static void t_missing_only_lists_menu_products_without_a_recipe(ctest_t *test) {
    CHECK(test, with_recipes());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_LIST, "{\"missing_only\":true}", "102 | Lemonade | Long drinks | no recipe\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_LIST, "{\"missing_only\":true,\"category\":\"Door\"}", "No products match.\n"));
}

static void t_the_offset_skips_listed_products(ctest_t *test) {
    CHECK(test, recipes_ask_bench_reset() && bench_menu());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_LIST, "{\"offset\":4}",
                                "305 | Tonic water | Stock: Syrups & Mixers | stock item, bottle 1000 ml\n"
                                "410 | Lemon | Stock: Syrups & Mixers | stock item, pack 24 pieces\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_LIST, "{\"offset\":6}", "No products match.\n"));
}

static void t_a_full_length_name_is_listed_in_whole_letters(ctest_t *test) {
    CHECK(test, recipes_ask_bench_reset() && bench_menu());
    bench_item(BENCH_LEMONADE, BENCH_GROUP_DRINKS, "ЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖ");
    CHECK(test, recipes_ask_bench_preset());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_LIST, "{\"category\":\"Long drinks\"}",
                                "101 | Gin tonic | Long drinks | no recipe\n"
                                "102 | ЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖ | Long drinks | no recipe\n"));
}

static void t_list_arguments_are_checked(ctest_t *test) {
    CHECK(test, recipes_ask_bench_reset() && bench_menu());
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_LIST, "{\"colour\":1}", "unknown argument: colour.\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_LIST, "{\"category\":\"Cocktails\"}", "category: there is no such category\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_LIST, "{\"category\":99}", "category: there is no such category\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_LIST, "{\"category\":true}", "category must be a category name or number\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_LIST, "{\"missing_only\":1}", "missing_only must be true or false\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_LIST, "{\"offset\":-1}", "offset must be a whole number from 0\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_LIST, "{\"offset\":\"2\"}", "offset must be a whole number from 0\n"));
}

static void stage_long_list(void) {
    static const uint32_t stocks[RECIPES_PARTS_MAX] = {601, 602, 603, 604, 605, 606, 607, 608};
    recipes_part parts[RECIPES_PARTS_MAX];
    bench_category(BENCH_GROUP_GIN, "Stock: Gin");
    for (uint32_t index = 0; index < RECIPES_PARTS_MAX; index++) {
        bench_item(stocks[index], BENCH_GROUP_GIN, "A stock item with a long enough name for the test");
        bench_size(stocks[index], RECIPES_UNIT_ML, 700000);
        parts[index] = (recipes_part){.stock = stocks[index], .amount_milli = 12345};
    }
    for (uint32_t product = 1000; product < 1200; product++) {
        bench_item(product, BENCH_GROUP_DRINKS, "A cocktail with a long name");
        bench_recipe(product, RECIPES_PARTS_MAX, parts);
    }
}

static uint32_t more_offset(const char *text) {
    char line[32];
    for (uint32_t offset = 1; offset < 512u; offset++) {
        snprintf(line, sizeof line, "More: offset %u\n", offset);
        if (strstr(text, line) != NULL) return offset;
    }
    return 0;
}

static uint32_t first_page_offset(ctest_t *test) {
    bool is_error = true;
    const char *text = NULL;
    CHECK(test, recipes_ask_bench_reset());
    stage_long_list();
    CHECK(test, recipes_ask_bench_preset());
    CHECK_EQ_I64(test, recipes_ask_bench_ask(RECIPES_TOOL_LIST, "{}"), EVTEST_OK);
    text = recipes_ask_bench_reply(&is_error);
    if (text == NULL || is_error) return 0;
    CHECK(test, strlen(text) > RECIPES_ASK_PAGE_BYTES);
    CHECK(test, strlen(text) < ROWS_TEXT_MAX);
    return more_offset(text);
}

static void t_a_long_list_is_cut_with_the_next_offset(ctest_t *test) {
    bool is_error = true;
    const char *text = NULL;
    uint32_t next = first_page_offset(test);
    char wanted[16] = "{\"offset\":";
    CHECK(test, next > 10u && next < 200u);
    snprintf(wanted + 10, sizeof wanted - 10, "%u}", next);
    CHECK_EQ_I64(test, recipes_ask_bench_ask(RECIPES_TOOL_LIST, wanted), EVTEST_OK);
    text = recipes_ask_bench_reply(&is_error);
    snprintf(wanted, sizeof wanted, "%u | ", 1000u + next - RECIPES_PARTS_MAX);
    CHECK(test, text != NULL && strncmp(text, wanted, strlen(wanted)) == 0);
}

static void t_get_shows_a_recipe_with_sizes(ctest_t *test) {
    CHECK(test, with_recipes());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":101}",
                                "101 | Gin tonic | Long drinks\n"
                                "- 40 ml House gin (201), bottle 700 ml\n"
                                "- 100 ml Tonic water (305), bottle 1000 ml\n"
                                "- 0.5 pieces Lemon (410), pack 24 pieces\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":\"118\"}", "118 | Entry 10 | Door\nUses no stock.\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":102}", "102 | Lemonade | Long drinks\nNo recipe yet.\n"));
}

static void t_get_shows_a_stock_item_and_its_users(ctest_t *test) {
    CHECK(test, with_recipes());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":201}",
                                "201 | House gin | Stock: Gin\nStock item, bottle 700 ml; used by 1 recipes.\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":410}",
                                "410 | Lemon | Stock: Syrups & Mixers\nStock item, pack 24 pieces; used by 1 recipes.\n"));
}

static void t_get_shows_a_recipe_whose_product_left_the_menu(ctest_t *test) {
    static const recipes_part gin[] = {{BENCH_GIN, 1000}};
    CHECK(test, recipes_ask_bench_reset());
    bench_recipe(777, 1, gin);
    CHECK(test, bench_menu());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":777}",
                                "777 | (not on the POS menu)\n- 1 ml House gin (201), bottle 700 ml\n"));
}

static void t_get_arguments_are_checked(ctest_t *test) {
    CHECK(test, recipes_ask_bench_reset() && bench_menu());
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_GET, "{}", "product is required\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_GET, "{\"product\":0}", "product must be a POS product id such as 101\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_GET, "{\"product\":\"new-4\"}", "product must be a POS product id such as 101\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_GET, "{\"product\":[1]}", "product must be a POS product id such as 101\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_GET, "{\"product\":999}", "product: there is no product 999\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_GET, "{\"product\":101,\"x\":1}", "unknown argument: x.\n"));
}

static void t_a_broken_call_gets_the_failure_text(ctest_t *test) {
    static const char broken[] = "Failed: the recipes are not available.\n";
    CHECK(test, recipes_ask_bench_reset() && bench_menu());
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_GET, "[]", broken));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_GET, "{", broken));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOLS, "{}", broken));
    CHECK(test, recipes_ask_bench_refused_is(CALL_TOOL_MAX, "{}", broken));
}

static void t_a_worker_is_refused(ctest_t *test) {
    call_request call = bench_call(RECIPES_TOOL_GET, 2);
    CHECK(test, recipes_ask_bench_reset() && bench_menu());
    for (uint8_t caller = 4; caller <= 5; caller++) {
        call.ticket.caller = caller;
        CHECK_EQ_I64(test, recipes_ask_bench_send(&call, "{}", 2), EVTEST_OK);
        CHECK_EQ_U64(test, recipes_ask_bench_outputs(), 0);
    }
}

CTEST_SUITE("recipes_ask_read",
            {"the_list_shows_every_product_in_id_order", t_the_list_shows_every_product_in_id_order},
            {"the_list_shows_recipes_and_products_without_stock", t_the_list_shows_recipes_and_products_without_stock},
            {"missing_only_lists_menu_products_without_a_recipe", t_missing_only_lists_menu_products_without_a_recipe},
            {"the_offset_skips_listed_products", t_the_offset_skips_listed_products},
            {"a_full_length_name_is_listed_in_whole_letters", t_a_full_length_name_is_listed_in_whole_letters},
            {"list_arguments_are_checked", t_list_arguments_are_checked},
            {"a_long_list_is_cut_with_the_next_offset", t_a_long_list_is_cut_with_the_next_offset},
            {"get_shows_a_recipe_with_sizes", t_get_shows_a_recipe_with_sizes},
            {"get_shows_a_stock_item_and_its_users", t_get_shows_a_stock_item_and_its_users},
            {"get_shows_a_recipe_whose_product_left_the_menu", t_get_shows_a_recipe_whose_product_left_the_menu},
            {"get_arguments_are_checked", t_get_arguments_are_checked},
            {"a_broken_call_gets_the_failure_text", t_a_broken_call_gets_the_failure_text},
            {"a_worker_is_refused", t_a_worker_is_refused})
