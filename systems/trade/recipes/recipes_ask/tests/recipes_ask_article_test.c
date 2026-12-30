#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "systems/trade/recipes/recipes_ask/tests/recipes_ask_data_kit.h"

enum { ARTICLE_KEG = 1000000001, ARTICLE_DRINK = 101, ARTICLE_BOTTLE = 102 };

static const char article_longest[] = "Abcdefgh Abcdefgh Abcdefgh Abcdefgh Abcdefgh 123";

static void article_named(uint32_t product, int32_t pack_milli, const char *name) {
    recipes_book *book = recipes_ask_bench_book();
    recipes_ask_kit_marked_article(product, pack_milli, "175000001", "W-75");
    memcpy(book->links[book->link_count - 1u].name, name, strlen(name));
}

static bool article_seed(const char *name) {
    static const recipes_part parts[] = {{ARTICLE_KEG, 90000}};
    if (!recipes_ask_bench_reset()) return false;
    article_named(ARTICLE_KEG, 750000, name);
    bench_recipe(ARTICLE_DRINK, 1, parts);
    return bench_menu();
}

static bool article_cell_is(const char *wanted) {
    rows_data data;
    rows_place row = {0};
    rows_place part = {0};
    call_reply fixed = {0};
    return recipes_ask_kit_open(RECIPES_TOOL_GET, "{\"product\":101}", &fixed, &data) && rows_data_next(&data, &row) &&
           recipes_ask_kit_part_at(&data, row, 0, &part) && recipes_ask_kit_text_is(&data, part, "name", wanted);
}

static void t_a_part_shows_the_name_and_the_code_of_its_article(ctest_t *test) {
    CHECK(test, article_seed("House brut 0.75"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":101}",
                                "101 | Gin tonic | Long drinks\n"
                                "- 90 ml House brut 0.75 (W-75) (1000000001), bottle 750 ml\n"));
    CHECK(test, article_cell_is("House brut 0.75 (W-75)"));
}

static void t_the_list_shows_the_name_too(ctest_t *test) {
    rows_data data;
    rows_place row = {0};
    call_reply fixed = {0};
    CHECK(test, article_seed("House brut 0.75"));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_LIST, "{\"category\":\"Long drinks\"}",
                                "101 | Gin tonic | Long drinks | 90 ml House brut 0.75 (W-75) (1000000001)\n"
                                "102 | Lemonade | Long drinks | no recipe\n"));
    CHECK(test, recipes_ask_kit_open(RECIPES_TOOL_LIST, "{\"category\":\"Long drinks\"}", &fixed, &data) && rows_data_next(&data, &row));
    CHECK(test, recipes_ask_kit_text_is(&data, row, "summary", "90 ml House brut 0.75 (W-75)"));
}

static void t_an_article_without_a_name_keeps_the_old_words(ctest_t *test) {
    CHECK(test, article_seed(""));
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":101}",
                                "101 | Gin tonic | Long drinks\n"
                                "- 90 ml supplier article W-75 (1000000001), bottle 750 ml\n"));
    CHECK(test, article_cell_is("supplier article W-75"));
}

static void t_a_code_without_an_article_keeps_the_old_words(ctest_t *test) {
    CHECK(test, article_seed("House brut 0.75"));
    recipes_ask_bench_book()->link_count = 0;
    CHECK(test, recipes_ask_bench_preset());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":101}",
                                "101 | Gin tonic | Long drinks\n"
                                "- 90 (no unit) (no name) (1000000001), no size\n"));
    CHECK(test, article_cell_is("(no name)"));
}

static void t_a_name_and_a_code_of_the_longest_length_stay_whole(ctest_t *test) {
    CHECK_EQ_U64(test, strlen(article_longest), 48);
    CHECK(test, article_seed(article_longest));
    memcpy(recipes_ask_bench_book()->links[0].code, "CODE-CODE-CODE-CODE-1234", 24);
    CHECK(test, recipes_ask_bench_preset());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":101}",
                                "101 | Gin tonic | Long drinks\n"
                                "- 90 ml Abcdefgh Abcdefgh Abcdefgh Abcdefgh Abcdefgh 123 (CODE-CODE-CODE-CODE-1234) (1000000001), bottle 750 ml\n"));
    CHECK(test, article_cell_is("Abcdefgh Abcdefgh Abcdefgh Abcdefgh Abcdefgh 123 (CODE-CODE-CODE-CODE-1234)"));
}

static void t_a_product_of_the_menu_keeps_its_own_name(ctest_t *test) {
    static const recipes_part parts[] = {{ARTICLE_BOTTLE, 400}};
    CHECK(test, recipes_ask_bench_reset());
    article_named(ARTICLE_BOTTLE, 24000, "Case of lemonade");
    bench_recipe(ARTICLE_DRINK, 1, parts);
    CHECK(test, bench_menu());
    CHECK(test, recipes_ask_bench_answer_is(RECIPES_TOOL_GET, "{\"product\":101}",
                                "101 | Gin tonic | Long drinks\n"
                                "- 0.4 pieces Lemonade (102), pack 24 pieces\n"));
    CHECK(test, article_cell_is("Lemonade"));
}

CTEST_SUITE("recipes_ask_article",
            {"a_part_shows_the_name_and_the_code_of_its_article", t_a_part_shows_the_name_and_the_code_of_its_article},
            {"the_list_shows_the_name_too", t_the_list_shows_the_name_too},
            {"an_article_without_a_name_keeps_the_old_words", t_an_article_without_a_name_keeps_the_old_words},
            {"a_code_without_an_article_keeps_the_old_words", t_a_code_without_an_article_keeps_the_old_words},
            {"a_name_and_a_code_of_the_longest_length_stay_whole", t_a_name_and_a_code_of_the_longest_length_stay_whole},
            {"a_product_of_the_menu_keeps_its_own_name", t_a_product_of_the_menu_keeps_its_own_name})
