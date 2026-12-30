#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/rows/rows.h"
#include "systems/trade/recipes/recipes_ask/tests/recipes_ask_data_kit.h"

enum { PAGE_WORDS = 4096, PAGE_KEG = 1000000001 };

static unsigned char page_place[ROWS_TAIL_MAX];
static char page_words[PAGE_WORDS];
static char page_cells[PAGE_WORDS];
static char page_want[PAGE_WORDS];

static core_str_t page_kept(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static const char *page_says(uint32_t product) {
    recipes_ask_place place = {.place = page_place, .capacity = sizeof page_place};
    rows_words shown = {.place = page_cells, .capacity = sizeof page_cells, .shown = page_kept, .broken = core_str_from_cstr("(broken)")};
    rows_data data;
    rows_place row = {0};
    core_buf_t out;
    json_writer_t writer;
    memset(page_words, 0, sizeof page_words);
    if (!recipes_ask_product_collect(bench_kept(), product, &place)) return "no answer";
    if (place.bytes == 0u) return "";
    if (!rows_data_open(&data, page_place, place.bytes, &recipes_ask_page_table) || !rows_data_next(&data, &row)) return "no row";
    if (!core_buf_init(&out, page_words, sizeof page_words - 1u) || !json_w_init(&writer, &out)) return "no room";
    return rows_data_write(&data, row, &shown, &writer) && !rows_data_next(&data, &row) ? page_words : "not written";
}

static bool page_seed(void) {
    static const recipes_part drink[] = {{BENCH_GIN, 40000}, {BENCH_LEMON, 2500}, {PAGE_KEG, 1000}};
    if (!recipes_ask_bench_reset()) return false;
    bench_recipe(BENCH_GIN_TONIC, 3, drink);
    bench_recipe(BENCH_ENTRY, 0, NULL);
    return bench_menu();
}

static void t_a_recipe_is_told_part_by_part(ctest_t *test) {
    CHECK(test, page_seed());
    CHECK_EQ_STR(test, page_says(BENCH_GIN_TONIC),
                 "{\"id\":\"101\",\"name\":\"Gin tonic\",\"on_menu\":true,\"stock\":false,\"recipe\":\"parts\",\"size_milli\":null,"
                 "\"unit\":null,\"used_by_count\":null,\"more_users_count\":null,\"parts\":[{\"id\":\"201\","
                 "\"to_product\":\"product:201\",\"role\":\"part\",\"name\":\"House gin\",\"amount_milli\":40000,\"unit\":\"ml\"},"
                 "{\"id\":\"410\",\"to_product\":\"product:410\",\"role\":\"part\",\"name\":\"Lemon\",\"amount_milli\":2500,"
                 "\"unit\":\"piece\"}],\"plain\":[{\"id\":\"1000000001\",\"role\":\"part\",\"product_number\":1000000001,"
                 "\"amount_milli\":1000,\"name\":null,\"article_code\":null,\"unit\":null}]}");
}

static void t_a_product_without_parts_says_why(ctest_t *test) {
    CHECK(test, page_seed());
    CHECK_EQ_STR(test, page_says(BENCH_LEMONADE),
                 "{\"id\":\"102\",\"name\":\"Lemonade\",\"on_menu\":true,\"stock\":false,\"recipe\":\"none\",\"size_milli\":null,"
                 "\"unit\":null,\"used_by_count\":null,\"more_users_count\":null,\"parts\":[],\"plain\":[]}");
    CHECK_EQ_STR(test, page_says(BENCH_ENTRY),
                 "{\"id\":\"118\",\"name\":\"Entry 10\",\"on_menu\":true,\"stock\":false,\"recipe\":\"empty\",\"size_milli\":null,"
                 "\"unit\":null,\"used_by_count\":null,\"more_users_count\":null,\"parts\":[],\"plain\":[]}");
}

static void t_a_stock_item_tells_its_size_and_its_use(ctest_t *test) {
    CHECK(test, page_seed());
    CHECK_EQ_STR(test, page_says(BENCH_GIN),
                 "{\"id\":\"201\",\"name\":\"House gin\",\"on_menu\":true,\"stock\":true,\"recipe\":\"none\",\"size_milli\":700000,"
                 "\"unit\":\"ml\",\"used_by_count\":1,\"more_users_count\":0,\"parts\":[{\"id\":\"101\","
                 "\"to_product\":\"product:101\",\"role\":\"user\",\"name\":\"Gin tonic\",\"amount_milli\":40000,\"unit\":\"ml\"}],"
                 "\"plain\":[]}");
    CHECK_EQ_STR(test, page_says(BENCH_TONIC),
                 "{\"id\":\"305\",\"name\":\"Tonic water\",\"on_menu\":true,\"stock\":true,\"recipe\":\"none\",\"size_milli\":1000000,"
                 "\"unit\":\"ml\",\"used_by_count\":0,\"more_users_count\":0,\"parts\":[],\"plain\":[]}");
}

static void t_a_stock_item_names_the_drinks_that_use_it(ctest_t *test) {
    static const recipes_part first[] = {{BENCH_GIN, 40000}};
    static const recipes_part second[] = {{BENCH_GIN, 20500}};
    static const recipes_part lemon_first[] = {{BENCH_LEMON, 1000}};
    static const recipes_part keg_first[] = {{PAGE_KEG, 40000}};
    CHECK(test, recipes_ask_bench_reset());
    bench_category(BENCH_GROUP_GIN, "Stock: Gin");
    bench_category(BENCH_GROUP_DRINKS, "Drinks");
    bench_item(BENCH_GIN, BENCH_GROUP_GIN, "House gin");
    bench_item(BENCH_LEMON, BENCH_GROUP_GIN, "Lemon");
    bench_item(PAGE_KEG, BENCH_GROUP_GIN, "House keg");
    bench_item(BENCH_GIN_TONIC, BENCH_GROUP_DRINKS, "Gin tonic");
    bench_item(BENCH_LEMONADE, BENCH_GROUP_DRINKS, "Half gin");
    bench_item(BENCH_ENTRY, BENCH_GROUP_DRINKS, "Lemon wedge");
    bench_item(BENCH_BEER, BENCH_GROUP_DRINKS, "Ununit drink");
    bench_size(BENCH_GIN, RECIPES_UNIT_ML, 700000);
    bench_size(BENCH_LEMON, RECIPES_UNIT_PIECE, 10000);
    bench_recipe(BENCH_GIN_TONIC, 1, first);
    bench_recipe(BENCH_LEMONADE, 1, second);
    bench_recipe(BENCH_ENTRY, 1, lemon_first);
    bench_recipe(BENCH_BEER, 1, keg_first);
    CHECK(test, recipes_ask_bench_preset());
    CHECK_EQ_STR(test, page_says(BENCH_GIN),
                 "{\"id\":\"201\",\"name\":\"House gin\",\"on_menu\":true,\"stock\":true,\"recipe\":\"none\",\"size_milli\":700000,"
                 "\"unit\":\"ml\",\"used_by_count\":2,\"more_users_count\":0,\"parts\":[{\"id\":\"101\","
                 "\"to_product\":\"product:101\",\"role\":\"user\",\"name\":\"Gin tonic\",\"amount_milli\":40000,\"unit\":\"ml\"},"
                 "{\"id\":\"102\",\"to_product\":\"product:102\",\"role\":\"user\",\"name\":\"Half gin\",\"amount_milli\":20500,"
                 "\"unit\":\"ml\"}],\"plain\":[]}");
}

static void t_a_stock_item_formats_piece_and_unknown_unit(ctest_t *test) {
    static const recipes_part lemon_first[] = {{BENCH_LEMON, 1000}};
    static const recipes_part keg_first[] = {{PAGE_KEG, 40000}};
    CHECK(test, recipes_ask_bench_reset());
    bench_category(BENCH_GROUP_GIN, "Stock: Gin");
    bench_category(BENCH_GROUP_DRINKS, "Drinks");
    bench_item(BENCH_LEMON, BENCH_GROUP_GIN, "Lemon");
    bench_item(PAGE_KEG, BENCH_GROUP_GIN, "House keg");
    bench_item(BENCH_ENTRY, BENCH_GROUP_DRINKS, "Lemon wedge");
    bench_item(BENCH_BEER, BENCH_GROUP_DRINKS, "Ununit drink");
    bench_size(BENCH_LEMON, RECIPES_UNIT_PIECE, 10000);
    bench_recipe(BENCH_ENTRY, 1, lemon_first);
    bench_recipe(BENCH_BEER, 1, keg_first);
    CHECK(test, recipes_ask_bench_preset());
    CHECK_EQ_STR(test, page_says(BENCH_LEMON),
                 "{\"id\":\"410\",\"name\":\"Lemon\",\"on_menu\":true,\"stock\":true,\"recipe\":\"none\",\"size_milli\":10000,"
                 "\"unit\":\"piece\",\"used_by_count\":1,\"more_users_count\":0,\"parts\":[{\"id\":\"118\","
                 "\"to_product\":\"product:118\",\"role\":\"user\",\"name\":\"Lemon wedge\",\"amount_milli\":1000,"
                 "\"unit\":\"piece\"}],\"plain\":[]}");
    CHECK_EQ_STR(test, page_says(PAGE_KEG),
                 "{\"id\":\"1000000001\",\"name\":\"House keg\",\"on_menu\":true,\"stock\":true,\"recipe\":\"none\","
                 "\"used_by_count\":1,\"more_users_count\":0,\"size_milli\":null,\"unit\":null,\"parts\":[{\"id\":\"119\","
                 "\"to_product\":\"product:119\",\"role\":\"user\",\"name\":\"Ununit drink\",\"amount_milli\":40000,\"unit\":null}],"
                 "\"plain\":[]}");
}

static bool page_seed_many(uint32_t total) {
    static const recipes_part gin[] = {{BENCH_GIN, 40000}};
    if (!recipes_ask_bench_reset()) return false;
    bench_category(BENCH_GROUP_GIN, "Stock: Gin");
    bench_category(BENCH_GROUP_DRINKS, "Drinks");
    bench_item(BENCH_GIN, BENCH_GROUP_GIN, "House gin");
    bench_size(BENCH_GIN, RECIPES_UNIT_ML, 700000);
    for (uint32_t index = 0; index < total; index++) {
        uint32_t product = 1000u + index;
        if (index < 511u) bench_item(product, BENCH_GROUP_DRINKS, "D");
        bench_recipe(product, 1, gin);
    }
    return recipes_ask_bench_preset();
}

static uint32_t page_count_parts(const char *json) {
    const char *cursor = strstr(json, "\"parts\":[");
    uint32_t count = 0;
    if (cursor == NULL) return 0;
    while ((cursor = strstr(cursor, "{\"id\":\"")) != NULL) {
        count++;
        cursor += 7;
    }
    return count;
}

static void page_check_cap(ctest_t *test, uint32_t total, const char *counts) {
    const char *json = NULL;
    uint32_t rows_want = total > 20u ? 20u : total;
    CHECK(test, page_seed_many(total));
    json = page_says(BENCH_GIN);
    CHECK(test, strstr(json, counts) != NULL);
    CHECK_EQ_U64(test, page_count_parts(json), rows_want);
}

static void t_a_stock_item_caps_its_drinks_at_twenty(ctest_t *test) {
    page_check_cap(test, 20, "\"used_by_count\":20,\"more_users_count\":0,");
    page_check_cap(test, 21, "\"used_by_count\":21,\"more_users_count\":1,");
    page_check_cap(test, 512, "\"used_by_count\":512,\"more_users_count\":492,");
}

static void t_a_stock_item_in_the_last_place_keeps_its_amount(ctest_t *test) {
    static const recipes_part parts[RECIPES_PARTS_MAX] = {{1, 1000}, {2, 2000}, {3, 3000}, {4, 4000},
                                                          {5, 5000}, {6, 6000}, {7, 7000}, {BENCH_GIN, 35500}};
    CHECK(test, recipes_ask_bench_reset());
    bench_category(BENCH_GROUP_GIN, "Stock: Gin");
    bench_category(BENCH_GROUP_DRINKS, "Drinks");
    bench_item(BENCH_GIN, BENCH_GROUP_GIN, "House gin");
    bench_size(BENCH_GIN, RECIPES_UNIT_ML, 700000);
    bench_item(BENCH_GIN_TONIC, BENCH_GROUP_DRINKS, "Big drink");
    bench_recipe(BENCH_GIN_TONIC, RECIPES_PARTS_MAX, parts);
    CHECK(test, recipes_ask_bench_preset());
    CHECK_EQ_STR(test, page_says(BENCH_GIN),
                 "{\"id\":\"201\",\"name\":\"House gin\",\"on_menu\":true,\"stock\":true,\"recipe\":\"none\",\"size_milli\":700000,"
                 "\"unit\":\"ml\",\"used_by_count\":1,\"more_users_count\":0,\"parts\":[{\"id\":\"101\","
                 "\"to_product\":\"product:101\",\"role\":\"user\",\"name\":\"Big drink\",\"amount_milli\":35500,\"unit\":\"ml\"}],"
                 "\"plain\":[]}");
}

static void t_a_drink_gone_from_the_menu_has_no_link(ctest_t *test) {
    static const recipes_part gin[] = {{BENCH_GIN, 40000}};
    CHECK(test, recipes_ask_bench_reset());
    bench_category(BENCH_GROUP_GIN, "Stock: Gin");
    bench_category(BENCH_GROUP_DRINKS, "Drinks");
    bench_item(BENCH_GIN, BENCH_GROUP_GIN, "House gin");
    bench_size(BENCH_GIN, RECIPES_UNIT_ML, 700000);
    bench_item(BENCH_LEMONADE, BENCH_GROUP_DRINKS, "Second drink");
    bench_recipe(BENCH_GIN_TONIC, 1, gin);
    bench_recipe(BENCH_LEMONADE, 1, gin);
    CHECK(test, recipes_ask_bench_preset());
    CHECK_EQ_STR(test, page_says(BENCH_GIN),
                 "{\"id\":\"201\",\"name\":\"House gin\",\"on_menu\":true,\"stock\":true,\"recipe\":\"none\",\"size_milli\":700000,"
                 "\"unit\":\"ml\",\"used_by_count\":2,\"more_users_count\":0,\"parts\":[{\"id\":\"102\","
                 "\"to_product\":\"product:102\",\"role\":\"user\",\"name\":\"Second drink\",\"amount_milli\":40000,\"unit\":\"ml\"}],"
                 "\"plain\":[{\"id\":\"101\",\"role\":\"user\",\"product_number\":101,\"amount_milli\":40000,\"unit\":\"ml\","
                 "\"name\":null,\"article_code\":null}]}");
}

static void t_a_drink_name_keeps_two_byte_letters_and_marks_empty(ctest_t *test) {
    static const recipes_part gin[] = {{BENCH_GIN, 40000}};
    char long_name[56];
    core_buf_t out;
    for (uint32_t index = 0; index < 27; index++) {
        long_name[index * 2] = (char)0xC3;
        long_name[index * 2 + 1] = (char)0xA9;
    }
    long_name[54] = 'x';
    long_name[55] = 0;
    CHECK(test, recipes_ask_bench_reset());
    bench_category(BENCH_GROUP_GIN, "Stock: Gin");
    bench_category(BENCH_GROUP_DRINKS, "Drinks");
    bench_item(BENCH_GIN, BENCH_GROUP_GIN, "House gin");
    bench_size(BENCH_GIN, RECIPES_UNIT_ML, 700000);
    bench_item(BENCH_GIN_TONIC, BENCH_GROUP_DRINKS, long_name);
    bench_item(BENCH_LEMONADE, BENCH_GROUP_DRINKS, "");
    bench_recipe(BENCH_GIN_TONIC, 1, gin);
    bench_recipe(BENCH_LEMONADE, 1, gin);
    CHECK(test, recipes_ask_bench_preset());
    CHECK(test, core_buf_init(&out, page_want, sizeof page_want));
    core_buf_put_str(&out, core_str_from_cstr("\"parts\":[{\"id\":\"101\",\"to_product\":\"product:101\",\"role\":\"user\",\"name\":\""));
    core_buf_put_str(&out, core_str_from_cstr(long_name));
    core_buf_put_str(&out, core_str_from_cstr("\",\"amount_milli\":40000,\"unit\":\"ml\"},{\"id\":\"102\",\"to_product\":\"product:102\",\"role\":\"user\","
                                              "\"amount_milli\":40000,\"unit\":\"ml\",\"name\":null}],\"plain\":[]}"));
    CHECK(test, strstr(page_says(BENCH_GIN), page_want) != NULL);
}

static void t_a_stock_item_with_its_own_recipe(ctest_t *test) {
    static const recipes_part gin_own[] = {{BENCH_LEMON, 1000}};
    static const recipes_part uses_gin[] = {{BENCH_GIN, 40000}};
    CHECK(test, recipes_ask_bench_reset());
    bench_category(BENCH_GROUP_GIN, "Stock: Gin");
    bench_category(BENCH_GROUP_DRINKS, "Drinks");
    bench_item(BENCH_GIN, BENCH_GROUP_GIN, "House gin");
    bench_item(BENCH_LEMON, BENCH_GROUP_GIN, "Lemon");
    bench_item(BENCH_GIN_TONIC, BENCH_GROUP_DRINKS, "Gin tonic");
    bench_size(BENCH_GIN, RECIPES_UNIT_ML, 700000);
    bench_size(BENCH_LEMON, RECIPES_UNIT_PIECE, 10000);
    bench_recipe(BENCH_GIN, 1, gin_own);
    bench_recipe(BENCH_GIN_TONIC, 1, uses_gin);
    CHECK(test, recipes_ask_bench_preset());
    CHECK_EQ_STR(test, page_says(BENCH_GIN),
                 "{\"id\":\"201\",\"name\":\"House gin\",\"on_menu\":true,\"stock\":true,\"recipe\":\"parts\",\"size_milli\":700000,"
                 "\"unit\":\"ml\",\"used_by_count\":1,\"more_users_count\":null,\"parts\":[{\"id\":\"410\","
                 "\"to_product\":\"product:410\",\"role\":\"part\",\"name\":\"Lemon\",\"amount_milli\":1000,\"unit\":\"piece\"}],"
                 "\"plain\":[]}");

    bench_recipe(BENCH_GIN, 0, NULL);
    CHECK(test, recipes_ask_bench_preset());
    CHECK_EQ_STR(test, page_says(BENCH_GIN),
                 "{\"id\":\"201\",\"name\":\"House gin\",\"on_menu\":true,\"stock\":true,\"recipe\":\"empty\",\"size_milli\":700000,"
                 "\"unit\":\"ml\",\"used_by_count\":1,\"more_users_count\":0,\"parts\":[{\"id\":\"101\","
                 "\"to_product\":\"product:101\",\"role\":\"user\",\"name\":\"Gin tonic\",\"amount_milli\":40000,\"unit\":\"ml\"}],"
                 "\"plain\":[]}");
}

static void t_a_place_too_small_for_drinks_gives_no_answer(ctest_t *test) {
    recipes_ask_place full = {.place = page_place, .capacity = sizeof page_place};
    recipes_ask_place tiny = {.place = page_place, .capacity = 0};
    CHECK(test, page_seed());
    CHECK(test, recipes_ask_product_collect(bench_kept(), BENCH_TONIC, &full));
    CHECK(test, recipes_ask_product_collect(bench_kept(), BENCH_GIN, &full));
    tiny.capacity = full.bytes - 1u;
    tiny.bytes = 9;
    CHECK(test, !recipes_ask_product_collect(bench_kept(), BENCH_GIN, &tiny) && tiny.bytes == 0u);
    CHECK(test, recipes_ask_product_collect(bench_kept(), BENCH_TONIC, &tiny) && tiny.bytes > 0u);
}

static void t_a_product_nobody_knows_has_no_row(ctest_t *test) {
    recipes_ask_place place = {.place = page_place, .capacity = sizeof page_place, .bytes = 9};
    CHECK(test, page_seed());
    CHECK_EQ_STR(test, page_says(999), "");
    CHECK(test, !recipes_ask_product_collect(bench_kept(), 0, &place) && place.bytes == 0u);
    CHECK(test, !recipes_ask_product_collect(NULL, BENCH_GIN, &place));
    CHECK(test, !recipes_ask_product_collect(bench_kept(), BENCH_GIN, NULL));
    place.capacity = 3;
    CHECK(test, !recipes_ask_product_collect(bench_kept(), BENCH_GIN, &place) && place.bytes == 0u);
}

static void t_a_recipe_stays_when_its_product_or_its_parts_go(ctest_t *test) {
    static const recipes_part drink[] = {{BENCH_GIN, 40000}};
    CHECK(test, recipes_ask_bench_reset());
    bench_recipe(BENCH_GIN_TONIC, 1, drink);
    CHECK(test, recipes_ask_bench_preset());
    CHECK_EQ_STR(test, page_says(BENCH_GIN_TONIC),
                 "{\"id\":\"101\",\"on_menu\":false,\"stock\":false,\"recipe\":\"parts\",\"name\":null,\"size_milli\":null,"
                 "\"unit\":null,\"used_by_count\":null,\"more_users_count\":null,\"parts\":[],\"plain\":[{\"id\":\"201\","
                 "\"role\":\"part\",\"product_number\":201,\"amount_milli\":40000,\"name\":null,\"article_code\":null,\"unit\":null}]}");
    recipes_ask_kit_marked_article(BENCH_GIN, 750000, "175000001", "W-75");
    CHECK(test, recipes_ask_bench_preset());
    CHECK_EQ_STR(test, page_says(BENCH_GIN_TONIC),
                 "{\"id\":\"101\",\"on_menu\":false,\"stock\":false,\"recipe\":\"parts\",\"name\":null,\"size_milli\":null,"
                 "\"unit\":null,\"used_by_count\":null,\"more_users_count\":null,\"parts\":[],\"plain\":[{\"id\":\"201\","
                 "\"role\":\"part\",\"product_number\":201,\"article_code\":\"W-75\",\"amount_milli\":40000,\"unit\":\"piece\","
                 "\"name\":null}]}");
}

static void t_every_column_is_a_fact(ctest_t *test) {
    CHECK(test, rows_table_facts(&recipes_ask_page_table));
}

CTEST_SUITE("recipes_ask_page",
            {"every_column_is_a_fact", t_every_column_is_a_fact},
            {"a_recipe_is_told_part_by_part", t_a_recipe_is_told_part_by_part},
            {"a_product_without_parts_says_why", t_a_product_without_parts_says_why},
            {"a_stock_item_tells_its_size_and_its_use", t_a_stock_item_tells_its_size_and_its_use},
            {"a_stock_item_names_the_drinks_that_use_it", t_a_stock_item_names_the_drinks_that_use_it},
            {"a_stock_item_formats_piece_and_unknown_unit", t_a_stock_item_formats_piece_and_unknown_unit},
            {"a_stock_item_caps_its_drinks_at_twenty", t_a_stock_item_caps_its_drinks_at_twenty},
            {"a_stock_item_in_the_last_place_keeps_its_amount", t_a_stock_item_in_the_last_place_keeps_its_amount},
            {"a_drink_gone_from_the_menu_has_no_link", t_a_drink_gone_from_the_menu_has_no_link},
            {"a_drink_name_keeps_two_byte_letters_and_marks_empty", t_a_drink_name_keeps_two_byte_letters_and_marks_empty},
            {"a_stock_item_with_its_own_recipe", t_a_stock_item_with_its_own_recipe},
            {"a_place_too_small_for_drinks_gives_no_answer", t_a_place_too_small_for_drinks_gives_no_answer},
            {"a_product_nobody_knows_has_no_row", t_a_product_nobody_knows_has_no_row},
            {"a_recipe_stays_when_its_product_or_its_parts_go", t_a_recipe_stays_when_its_product_or_its_parts_go})
