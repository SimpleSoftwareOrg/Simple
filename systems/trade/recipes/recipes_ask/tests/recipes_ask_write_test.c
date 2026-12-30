#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/recipes/recipes_ask/tests/recipes_ask_bench.h"

static const char gin_tonic_set[] = "{\"product\":101,\"components\":[{\"stock\":201,\"amount\":40,\"unit\":\"ml\"},"
                                    "{\"stock\":\"305\",\"amount\":\"100\"}]}";

typedef struct fact {
    const void *fixed;
    uint32_t fixed_bytes;
    const void *tail;
    uint32_t tail_bytes;
} fact;

static bool fact_is(uint16_t kind, fact wanted) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    if (recipes_ask_bench_outputs() != 2u || recipes_ask_bench_output_kind(0) != kind || !recipes_ask_bench_output_payload(0, &payload, &bytes)) return false;
    if (bytes != wanted.fixed_bytes + wanted.tail_bytes || memcmp(payload, wanted.fixed, wanted.fixed_bytes) != 0) return false;
    return wanted.tail_bytes == 0u || memcmp(payload + wanted.fixed_bytes, wanted.tail, wanted.tail_bytes) == 0;
}

static void t_set_emits_the_recipe_and_shows_it(ctest_t *test) {
    static const recipes_part parts[] = {{BENCH_GIN, 40000}, {BENCH_TONIC, 100000}};
    recipes_recipe_set head = {.product = BENCH_GIN_TONIC, .count = 2};
    CHECK(test, recipes_ask_bench_reset() && bench_menu());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_SET, gin_tonic_set,
                                "Recipe set: 101 | Gin tonic | Long drinks\n"
                                "- 40 ml House gin (201), bottle 700 ml\n"
                                "- 100 ml Tonic water (305), bottle 1000 ml\n"));
    CHECK(test, fact_is(RECIPES_RECIPE_SET, (fact){&head, sizeof head, parts, sizeof parts}));
    CHECK_EQ_I64(test, recipes_ask_bench_fold_outputs(), EVTEST_OK);
    CHECK_EQ_U64(test, bench_kept()->recipe_count, 1);
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_LIST, "{\"category\":3,\"missing_only\":true}", "102 | Lemonade | Long drinks | no recipe\n"));
}

static void t_set_takes_decimals_and_an_empty_list(ctest_t *test) {
    static const recipes_part parts[] = {{BENCH_GIN, 12500}, {BENCH_LEMON, 125}};
    recipes_recipe_set head = {.product = BENCH_LEMONADE, .count = 2};
    recipes_recipe_set empty = {.product = BENCH_ENTRY};
    CHECK(test, recipes_ask_bench_reset() && bench_menu());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_SET,
                                "{\"product\":102,\"components\":[{\"stock\":201,\"amount\":12.5},{\"stock\":410,\"amount\":\"0.125\","
                                "\"unit\":\"piece\"}]}",
                                "Recipe set: 102 | Lemonade | Long drinks\n- 12.5 ml House gin (201), bottle 700 ml\n"
                                "- 0.125 pieces Lemon (410), pack 24 pieces\n"));
    CHECK(test, fact_is(RECIPES_RECIPE_SET, (fact){&head, sizeof head, parts, sizeof parts}));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_SET, "{\"product\":118,\"components\":[]}", "Recipe set: 118 | Entry 10 | Door\nUses no stock.\n"));
    CHECK(test, fact_is(RECIPES_RECIPE_SET, (fact){&empty, sizeof empty, NULL, 0}));
}

static void t_amounts_are_checked_at_their_limits(ctest_t *test) {
    static const char bad[] =
        "components[0].amount must be a number of ml or pieces above 0, at most 10000, with at most three decimals\n";
    CHECK(test, recipes_ask_bench_reset() && bench_menu());
    CHECK(test, recipes_ask_bench_ask(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"stock\":201,\"amount\":10000}]}") == EVTEST_OK);
    CHECK_EQ_U64(test, recipes_ask_bench_outputs(), 2);
    CHECK(test, recipes_ask_bench_ask(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"stock\":201,\"amount\":0.001}]}") == EVTEST_OK);
    CHECK_EQ_U64(test, recipes_ask_bench_outputs(), 2);
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"stock\":201,\"amount\":1e3}]}", bad));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"stock\":201,\"amount\":\"1.0005\"}]}", bad));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"stock\":201,\"amount\":\"1.\"}]}", bad));
}

static void t_amounts_out_of_range_are_refused(ctest_t *test) {
    static const char bad[] =
        "components[0].amount must be a number of ml or pieces above 0, at most 10000, with at most three decimals\n";
    CHECK(test, recipes_ask_bench_reset() && bench_menu());
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"stock\":201,\"amount\":10000.001}]}", bad));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"stock\":201,\"amount\":0}]}", bad));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"stock\":201,\"amount\":-1}]}", bad));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"stock\":201,\"amount\":1000000}]}", bad));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"stock\":201,\"amount\":true}]}", bad));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"stock\":201}]}",
                                 "components[0].amount is required\n"));
}

static void t_the_component_list_is_checked(ctest_t *test) {
    static const char list[] = "components must be a list of at most 8 stock items\n";
    CHECK(test, recipes_ask_bench_reset() && bench_menu());
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101}", "components is required\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":{}}", list));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[1,2,3,4,5,6,7,8,9]}", list));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"stock\":201,\"amount\":1},7]}",
                                 "components[1] must be an object with stock, amount and unit\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"stock\":201,\"amount\":1,\"size\":2}]}",
                                 "unknown argument: components[0].size.\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"amount\":1}]}",
                                 "components[0].stock is required\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"stock\":\"gin\",\"amount\":1}]}",
                                 "components[0].stock must be a POS product id such as 201\n"));
}

static void t_a_component_may_be_a_supplier_article(ctest_t *test) {
    bool is_error = true;
    CHECK(test, recipes_ask_bench_reset());
    bench_article(102, 24000);
    bench_article(1000000001, 750000);
    CHECK(test, bench_menu());
    CHECK(test, recipes_ask_bench_ask(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"stock\":1000000001,\"amount\":90,\"unit\":\"ml\"},"
                                            "{\"stock\":102,\"amount\":0.4,\"unit\":\"piece\"}]}") == EVTEST_OK);
    CHECK_EQ_U64(test, recipes_ask_bench_outputs(), 2);
    CHECK(test, strstr(recipes_ask_bench_reply(&is_error), "\n- 90 ml supplier article W-75 (1000000001), bottle 750 ml\n- 0.4 pieces ") != NULL);
    CHECK(test, strstr(recipes_ask_bench_reply(&is_error), " (102), pack 24 pieces\n") != NULL);
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"stock\":1000000001,\"amount\":1,\"unit\":\"piece\"}]}",
                                 "components[0].unit: product 1000000001 is measured in ml\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"stock\":1000000002,\"amount\":1}]}",
                                 "components[0].stock: no supplier article restocks 1000000002; add one with set_article first\n"));
}

static void t_each_component_must_be_a_sized_stock_item_once(ctest_t *test) {
    CHECK(test, recipes_ask_bench_reset());
    bench_item(450, BENCH_GROUP_MIXERS, "Mint");
    CHECK(test, bench_menu());
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"stock\":102,\"amount\":1}]}",
                                 "components[0].stock: product 102 is not in a Stock: category\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"stock\":999,\"amount\":1}]}",
                                 "components[0].stock: product 999 is not on the POS menu\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"stock\":450,\"amount\":1}]}",
                                 "components[0].stock: product 450 has no size yet; set it with set_stock_size first\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET,
                                 "{\"product\":101,\"components\":[{\"stock\":201,\"amount\":1},{\"stock\":201,\"amount\":2}]}",
                                 "components[1].stock: product 201 is listed twice\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"stock\":410,\"amount\":1,\"unit\":\"ml\"}]}",
                                 "components[0].unit: product 410 is counted in pieces\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"stock\":201,\"amount\":1,\"unit\":\"piece\"}]}",
                                 "components[0].unit: product 201 is measured in ml\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[{\"stock\":201,\"amount\":1,\"unit\":\"cl\"}]}",
                                 "components[0].unit must be ml or piece\n"));
}

static void t_the_product_must_be_on_the_menu(ctest_t *test) {
    CHECK(test, recipes_ask_bench_reset() && bench_menu());
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"components\":[]}", "product is required\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":999,\"components\":[]}",
                                 "product: there is no product 999 on the POS menu\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":\"new-3\",\"components\":[]}",
                                 "product must be a POS product id such as 101\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[],\"note\":1}", "unknown argument: note.\n"));
}

static void t_a_full_book_takes_no_new_recipe_but_replaces_one(ctest_t *test) {
    CHECK(test, recipes_ask_bench_reset());
    for (uint32_t product = 5000; product < 5000u + RECIPES_KEEP_RECIPES - 1u; product++) bench_recipe(product, 0, NULL);
    bench_recipe(BENCH_GIN_TONIC, 0, NULL);
    bench_recipe(6000, 0, NULL);
    CHECK(test, bench_menu());
    CHECK_EQ_U64(test, recipes_ask_bench_book()->recipe_count, 512);
    CHECK_EQ_U64(test, recipes_ask_bench_book()->recipes_full, 1);
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET, "{\"product\":102,\"components\":[]}", "the recipe book is full: 512 recipes\n"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_SET, "{\"product\":101,\"components\":[]}",
                                            "Recipe set: 101 | Gin tonic | Long drinks\nUses no stock.\n"));
}

static void t_writes_need_a_signed_in_person(ctest_t *test) {
    static const char nobody[] = "Refused: you are not signed in as a person; nothing was changed.\n";
    bool is_error = false;
    const char *text = NULL;
    CHECK(test, recipes_ask_bench_reset() && bench_menu());
    CHECK_EQ_I64(test, recipes_ask_bench_ask_as(RECIPES_TOOL_SET, 0, gin_tonic_set), EVTEST_OK);
    text = recipes_ask_bench_reply(&is_error);
    CHECK(test, text != NULL && is_error && strcmp(text, nobody) == 0);
    CHECK_EQ_U64(test, recipes_ask_bench_outputs(), 1);
    CHECK_EQ_I64(test, recipes_ask_bench_ask_as(RECIPES_TOOL_SET_SIZE, 0, "{\"stock\":201,\"size\":750,\"unit\":\"ml\"}"), EVTEST_OK);
    CHECK_EQ_U64(test, recipes_ask_bench_outputs(), 1);
    CHECK_EQ_I64(test, recipes_ask_bench_ask_as(RECIPES_TOOL_LIST, 0, "{}"), EVTEST_OK);
    CHECK(test, recipes_ask_bench_reply(&is_error) != NULL && !is_error);
}

static void t_remove_drops_a_recipe(ctest_t *test) {
    static const recipes_part gin[] = {{BENCH_GIN, 40000}};
    recipes_recipe_dropped dropped = {.product = BENCH_GIN_TONIC};
    CHECK(test, recipes_ask_bench_reset());
    bench_recipe(BENCH_GIN_TONIC, 1, gin);
    CHECK(test, bench_menu());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_REMOVE, "{\"product\":101}", "Recipe removed: 101 | Gin tonic | Long drinks\n"));
    CHECK(test, fact_is(RECIPES_RECIPE_DROPPED, (fact){&dropped, sizeof dropped, NULL, 0}));
    CHECK_EQ_I64(test, recipes_ask_bench_fold_outputs(), EVTEST_OK);
    CHECK_EQ_U64(test, bench_kept()->recipe_count, 0);
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_REMOVE, "{\"product\":102}", "product: product 102 has no recipe\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_REMOVE, "{}", "product is required\n"));
}

static void t_set_size_emits_the_size(ctest_t *test) {
    recipes_size_set size = {.stock = BENCH_GIN, .unit = RECIPES_UNIT_ML, .size_milli = 750000};
    recipes_size_set pack = {.stock = 450, .unit = RECIPES_UNIT_PIECE, .size_milli = 12000};
    CHECK(test, recipes_ask_bench_reset());
    bench_item(450, BENCH_GROUP_MIXERS, "Mint");
    CHECK(test, bench_menu());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_SET_SIZE, "{\"stock\":201,\"size\":750,\"unit\":\"ml\"}",
                                "Size set: 201 | House gin | Stock: Gin: bottle 750 ml\n"));
    CHECK(test, fact_is(RECIPES_SIZE_SET, (fact){&size, sizeof size, NULL, 0}));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_SET_SIZE, "{\"stock\":450,\"size\":\"12\",\"unit\":\"pieces\"}",
                                "Size set: 450 | Mint | Stock: Syrups & Mixers: pack 12 pieces\n"));
    CHECK(test, fact_is(RECIPES_SIZE_SET, (fact){&pack, sizeof pack, NULL, 0}));
}

static void t_set_size_arguments_are_checked(ctest_t *test) {
    static const recipes_part gin[] = {{BENCH_GIN, 40000}};
    static const char size_bad[] = "size must be a number above 0, at most 100000, with at most three decimals\n";
    CHECK(test, recipes_ask_bench_reset());
    bench_recipe(BENCH_GIN_TONIC, 1, gin);
    CHECK(test, bench_menu());
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET_SIZE, "{\"stock\":201,\"size\":1,\"unit\":\"piece\"}",
                                 "unit: 1 recipes use this stock item in its old unit; change them first\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET_SIZE, "{\"stock\":101,\"size\":1,\"unit\":\"ml\"}",
                                 "stock: product 101 is not in a Stock: category\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET_SIZE, "{\"stock\":201,\"size\":0,\"unit\":\"ml\"}", size_bad));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET_SIZE, "{\"stock\":201,\"size\":100000.001,\"unit\":\"ml\"}", size_bad));
    CHECK(test, recipes_ask_bench_ask(RECIPES_TOOL_SET_SIZE, "{\"stock\":201,\"size\":100000,\"unit\":\"ml\"}") == EVTEST_OK);
    CHECK_EQ_U64(test, recipes_ask_bench_outputs(), 2);
}

static void t_set_size_needs_each_argument(ctest_t *test) {
    CHECK(test, recipes_ask_bench_reset() && bench_menu());
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET_SIZE, "{\"stock\":201,\"size\":7}", "unit is required\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET_SIZE, "{\"stock\":201,\"unit\":\"ml\"}", "size is required\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET_SIZE, "{\"size\":7,\"unit\":\"ml\"}", "stock is required\n"));
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET_SIZE, "{\"stock\":201,\"size\":7,\"unit\":1}", "unit must be ml or piece\n"));
}

static void t_a_full_size_table_takes_no_new_size(ctest_t *test) {
    CHECK(test, recipes_ask_bench_reset());
    for (uint32_t stock = 7000; stock < 7000u + RECIPES_KEEP_SIZES; stock++) bench_size(stock, RECIPES_UNIT_ML, 1000);
    bench_category(BENCH_GROUP_GIN, "Stock: Gin");
    bench_item(BENCH_GIN, BENCH_GROUP_GIN, "House gin");
    CHECK(test, recipes_ask_bench_preset());
    CHECK(test, recipes_ask_bench_refused_is(RECIPES_TOOL_SET_SIZE, "{\"stock\":201,\"size\":700,\"unit\":\"ml\"}",
                                 "the size table is full: 256 sizes\n"));
}

CTEST_SUITE("recipes_ask_write",
            {"set_emits_the_recipe_and_shows_it", t_set_emits_the_recipe_and_shows_it},
            {"set_takes_decimals_and_an_empty_list", t_set_takes_decimals_and_an_empty_list},
            {"amounts_are_checked_at_their_limits", t_amounts_are_checked_at_their_limits},
            {"amounts_out_of_range_are_refused", t_amounts_out_of_range_are_refused},
            {"the_component_list_is_checked", t_the_component_list_is_checked},
            {"a_component_may_be_a_supplier_article", t_a_component_may_be_a_supplier_article},
            {"each_component_must_be_a_sized_stock_item_once", t_each_component_must_be_a_sized_stock_item_once},
            {"the_product_must_be_on_the_menu", t_the_product_must_be_on_the_menu},
            {"a_full_book_takes_no_new_recipe_but_replaces_one", t_a_full_book_takes_no_new_recipe_but_replaces_one},
            {"writes_need_a_signed_in_person", t_writes_need_a_signed_in_person},
            {"remove_drops_a_recipe", t_remove_drops_a_recipe},
            {"set_size_emits_the_size", t_set_size_emits_the_size},
            {"set_size_arguments_are_checked", t_set_size_arguments_are_checked},
            {"set_size_needs_each_argument", t_set_size_needs_each_argument},
            {"a_full_size_table_takes_no_new_size", t_a_full_size_table_takes_no_new_size})
