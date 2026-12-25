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
    if (!bench_reset()) return false;
    bench_recipe(BENCH_GIN_TONIC, 3, drink);
    bench_recipe(BENCH_ENTRY, 0, NULL);
    return bench_menu();
}

static void t_a_recipe_is_told_part_by_part(ctest_t *test) {
    CHECK(test, page_seed());
    CHECK_EQ_STR(test, page_says(BENCH_GIN_TONIC), "{\"id\":\"101\",\"name\":\"Gin tonic\",\"notes\":[],\"parts\":["
                 "{\"id\":\"201\",\"open\":\"product:201\",\"amount\":\"40 ml\",\"name\":\"House gin\"},"
                 "{\"id\":\"410\",\"open\":\"product:410\",\"amount\":\"2.5 pieces\",\"name\":\"Lemon\"},"
                 "{\"id\":\"1000000001\",\"amount\":\"1\",\"name\":\"(no name)\"}]}");
}

static void t_a_product_without_parts_says_why(ctest_t *test) {
    CHECK(test, page_seed());
    CHECK_EQ_STR(test, page_says(BENCH_LEMONADE), "{\"id\":\"102\",\"name\":\"Lemonade\",\"notes\":[{\"words\":\"No recipe yet.\"}],\"parts\":[]}");
    CHECK_EQ_STR(test, page_says(BENCH_ENTRY), "{\"id\":\"118\",\"name\":\"Entry 10\",\"notes\":[{\"words\":\"Uses no stock.\"}],\"parts\":[]}");
}

static void t_a_stock_item_tells_its_size_and_its_use(ctest_t *test) {
    CHECK(test, page_seed());
    CHECK_EQ_STR(test, page_says(BENCH_GIN),
                 "{\"id\":\"201\",\"name\":\"House gin\",\"notes\":[{\"words\":\"Stock item, bottle 700 ml, used by 1 recipe.\"}],\"parts\":[]}");
    CHECK_EQ_STR(test, page_says(BENCH_TONIC),
                 "{\"id\":\"305\",\"name\":\"Tonic water\",\"notes\":[{\"words\":\"Stock item, bottle 1000 ml, used by 0 recipes.\"}],\"parts\":[]}");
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
    CHECK(test, bench_reset());
    bench_recipe(BENCH_GIN_TONIC, 1, drink);
    CHECK(test, bench_preset());
    CHECK_EQ_STR(test, page_says(BENCH_GIN_TONIC),
                 "{\"id\":\"101\",\"name\":\"not on the menu\",\"notes\":[],\"parts\":[{\"id\":\"201\",\"amount\":\"40\",\"name\":\"(no name)\"}]}");
    recipes_ask_kit_marked_article(BENCH_GIN, 750000, "175000001", "W-75");
    CHECK(test, bench_preset());
    CHECK_EQ_STR(test, page_says(BENCH_GIN_TONIC),
                 "{\"id\":\"101\",\"name\":\"not on the menu\",\"notes\":[],"
                 "\"parts\":[{\"id\":\"201\",\"amount\":\"40 pieces\",\"name\":\"supplier article W-75\"}]}");
}

CTEST_SUITE("recipes_ask_page",
            {"a_recipe_is_told_part_by_part", t_a_recipe_is_told_part_by_part},
            {"a_product_without_parts_says_why", t_a_product_without_parts_says_why},
            {"a_stock_item_tells_its_size_and_its_use", t_a_stock_item_tells_its_size_and_its_use},
            {"a_product_nobody_knows_has_no_row", t_a_product_nobody_knows_has_no_row},
            {"a_recipe_stays_when_its_product_or_its_parts_go", t_a_recipe_stays_when_its_product_or_its_parts_go})
