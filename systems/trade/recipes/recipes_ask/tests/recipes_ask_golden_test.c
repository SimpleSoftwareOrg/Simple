#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/trade/recipes/recipes_ask/tests/recipes_ask_bench.h"

enum {
    GOLDEN_UNSIZED = 420,
    GOLDEN_STOCK_RECIPE = 430,
    GOLDEN_ONE_PIECE = 440,
    GOLDEN_EIGHT = 120,
    GOLDEN_MISSING_MENU = 777,
    GOLDEN_NO_GROUP = 121,
    GOLDEN_EMPTY_NAME = 122,
    GOLDEN_DEAD_GROUP = 123,
    GOLDEN_DELETED = 124,
    GOLDEN_LINK = 1000000001,
    GOLDEN_UNKNOWN_STOCK = 999,
    GOLDEN_EMPTY_GROUP = 19,
    GOLDEN_DEAD_GROUP_ID = 95
};

static const char recipes_ask_golden_list_all[] =
    "101 | Gin tonic | Long drinks | 40 ml House gin (201); 100 ml Tonic water (305); 0.5 pieces Lemon (410)\n"
    "102 | Lemonade | Long drinks | no recipe\n"
    "118 | Entry 10 | Door | uses no stock\n"
    "120 | Eight parts | Long drinks | 1 ml House gin (201); 2 ml Tonic water (305); 1 piece Lemon (410); "
    "3 (no unit) (no name) (420); 4 (no unit) (no name) (430); 5 pieces One piece (440); "
    "6 ml supplier article W-75 (1000000001); 7 (no unit) (no name) (999)\n"
    "121 | No group | (no category) | no recipe\n"
    "122 | (no name) | (no name) | no recipe\n"
    "123 | Dead group | (no category) | no recipe\n"
    "201 | House gin | Stock: Gin | stock item, bottle 700 ml\n"
    "305 | Tonic water | Stock: Syrups & Mixers | stock item, bottle 1000 ml\n"
    "410 | Lemon | Stock: Syrups & Mixers | stock item, pack 24 pieces\n"
    "420 | (no name) | Stock: Gin | stock item, no size\n"
    "430 | (no name) | Stock: Gin | stock item, no size\n"
    "440 | One piece | Stock: Syrups & Mixers | stock item, pack 1 piece\n";

static void recipes_ask_golden_deleted_item(uint32_t pos_id, uint32_t group, const char *name) {
    pos_put_item item = {.pos_id = pos_id, .price_cents = 500, .groups = {group}, .n_groups = 1, .status = POS_STATUS_DELETED};
    pos_put_name named = {.pos_id = pos_id};
    uint32_t length = recipes_ask_bench_length(name);
    if (length > sizeof named.name) length = sizeof named.name;
    for (uint32_t index = 0; index < length; index++) {
        named.name[index] = name[index];
    }
    recipes_ask_bench_fold(TRADE_FOREIGN_POS_PUT_ITEM, &item, sizeof item);
    recipes_ask_bench_fold(TRADE_FOREIGN_POS_PUT_ITEM_NAME, &named, sizeof named);
}

static bool recipes_ask_golden_seed(void) {
    static const recipes_part gin_tonic[] = {{BENCH_GIN, 40000}, {BENCH_TONIC, 100000}, {BENCH_LEMON, 500}};
    static const recipes_part eight_parts[] = {{BENCH_GIN, 1000}, {BENCH_TONIC, 2000}, {BENCH_LEMON, 1000},
                                               {GOLDEN_UNSIZED, 3000}, {GOLDEN_STOCK_RECIPE, 4000},
                                               {GOLDEN_ONE_PIECE, 5000}, {GOLDEN_LINK, 6000}, {GOLDEN_UNKNOWN_STOCK, 7000}};
    static const recipes_part one_gin[] = {{BENCH_GIN, 125}};
    static const recipes_part tiny_lemon[] = {{BENCH_LEMON, 1}};
    if (!recipes_ask_bench_reset()) return false;
    bench_category(GOLDEN_EMPTY_GROUP, "");
    bench_item(GOLDEN_UNSIZED, BENCH_GROUP_GIN, "");
    bench_item(GOLDEN_STOCK_RECIPE, BENCH_GROUP_GIN, "");
    bench_item(GOLDEN_ONE_PIECE, BENCH_GROUP_MIXERS, "One piece");
    bench_size(GOLDEN_ONE_PIECE, RECIPES_UNIT_PIECE, 1000);
    bench_item(GOLDEN_EIGHT, BENCH_GROUP_DRINKS, "Eight parts");
    bench_item(GOLDEN_NO_GROUP, 0, "No group");
    bench_item(GOLDEN_EMPTY_NAME, GOLDEN_EMPTY_GROUP, "");
    bench_item(GOLDEN_DEAD_GROUP, GOLDEN_DEAD_GROUP_ID, "Dead group");
    recipes_ask_golden_deleted_item(GOLDEN_DELETED, BENCH_GROUP_DRINKS, "Removed drink");
    bench_article(GOLDEN_LINK, 750000);
    bench_recipe(BENCH_GIN_TONIC, 3, gin_tonic);
    bench_recipe(BENCH_ENTRY, 0, NULL);
    bench_recipe(GOLDEN_EIGHT, 8, eight_parts);
    bench_recipe(GOLDEN_STOCK_RECIPE, 1, one_gin);
    bench_recipe(GOLDEN_MISSING_MENU, 1, tiny_lemon);
    return bench_menu();
}

static void recipes_ask_golden_get_products(ctest_t *test) {
    CHECK(test, recipes_ask_golden_seed());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":101}",
                                "101 | Gin tonic | Long drinks\n"
                                "- 40 ml House gin (201), bottle 700 ml\n"
                                "- 100 ml Tonic water (305), bottle 1000 ml\n"
                                "- 0.5 pieces Lemon (410), pack 24 pieces\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":102}", "102 | Lemonade | Long drinks\nNo recipe yet.\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":118}", "118 | Entry 10 | Door\nUses no stock.\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":777}",
                                "777 | (not on the POS menu)\n"
                                "- 0.001 pieces Lemon (410), pack 24 pieces\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":121}", "121 | No group | (no category)\nNo recipe yet.\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":122}", "122 | (no name) | (no name)\nNo recipe yet.\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":123}", "123 | Dead group | (no category)\nNo recipe yet.\n"));
}

static void recipes_ask_golden_get_stock(ctest_t *test) {
    CHECK(test, recipes_ask_golden_seed());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":201}",
                                "201 | House gin | Stock: Gin\nStock item, bottle 700 ml; used by 3 recipes.\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":410}",
                                "410 | Lemon | Stock: Syrups & Mixers\nStock item, pack 24 pieces; used by 3 recipes.\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":420}",
                                "420 | (no name) | Stock: Gin\nStock item, no size; used by 1 recipes.\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":430}",
                                "430 | (no name) | Stock: Gin\nStock item, no size; used by 1 recipes.\n"
                                "- 0.125 ml House gin (201), bottle 700 ml\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":440}",
                                "440 | One piece | Stock: Syrups & Mixers\nStock item, pack 1 piece; used by 1 recipes.\n"));
}

static void recipes_ask_golden_get_eight_and_error(ctest_t *test) {
    CHECK(test, recipes_ask_golden_seed());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":120}",
                                "120 | Eight parts | Long drinks\n"
                                "- 1 ml House gin (201), bottle 700 ml\n"
                                "- 2 ml Tonic water (305), bottle 1000 ml\n"
                                "- 1 piece Lemon (410), pack 24 pieces\n"
                                "- 3 (no unit) (no name) (420), no size\n"
                                "- 4 (no unit) (no name) (430), no size\n"
                                "- 5 pieces One piece (440), pack 1 piece\n"
                                "- 6 ml supplier article W-75 (1000000001), bottle 750 ml\n"
                                "- 7 (no unit) (no name) (999), no size\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_GET, "{\"product\":999}", "product: there is no product 999\n"));
}

static void recipes_ask_golden_list_cases(ctest_t *test) {
    CHECK(test, recipes_ask_golden_seed());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_LIST, "{}", recipes_ask_golden_list_all));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_LIST, "{\"category\":\"Long drinks\"}",
                                "101 | Gin tonic | Long drinks | 40 ml House gin (201); 100 ml Tonic water (305); 0.5 pieces Lemon (410)\n"
                                "102 | Lemonade | Long drinks | no recipe\n"
                                "120 | Eight parts | Long drinks | 1 ml House gin (201); 2 ml Tonic water (305); 1 piece Lemon (410); "
                                "3 (no unit) (no name) (420); 4 (no unit) (no name) (430); 5 pieces One piece (440); "
                                "6 ml supplier article W-75 (1000000001); 7 (no unit) (no name) (999)\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_LIST, "{\"category\":4}", "118 | Entry 10 | Door | uses no stock\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_LIST, "{\"missing_only\":true}",
                                "102 | Lemonade | Long drinks | no recipe\n"
                                "121 | No group | (no category) | no recipe\n"
                                "122 | (no name) | (no name) | no recipe\n"
                                "123 | Dead group | (no category) | no recipe\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_LIST, "{\"offset\":12}",
                                "440 | One piece | Stock: Syrups & Mixers | stock item, pack 1 piece\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_LIST, "{\"offset\":13}", "No products match.\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_LIST, "{\"offset\":14}", "No products match.\n"));
}

static void recipes_ask_golden_empty_list(ctest_t *test) {
    CHECK(test, recipes_ask_bench_reset());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_LIST, "{}", "No products match.\n"));
}

CTEST_SUITE("recipes_ask_golden",
            {"get_products", recipes_ask_golden_get_products},
            {"get_stock", recipes_ask_golden_get_stock},
            {"get_eight_and_error", recipes_ask_golden_get_eight_and_error},
            {"list_cases", recipes_ask_golden_list_cases},
            {"empty_list", recipes_ask_golden_empty_list})
