#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/rows/rows.h"
#include "systems/trade/recipes/recipes_ask/tests/recipes_ask_data_kit.h"

enum {
    DATA_JSON_CAP = 32768,
    DATA_ARENA_CAP = 65536,
    DATA_WORDS_CAP = 4096,
    DATA_IDS_CAP = 64,
    DATA_GROUP_EXTRA_TWO = 21,
    DATA_GROUP_EXTRA_THREE = 22,
    DATA_GROUP_EXTRA_FOUR = 23,
    DATA_LINK_ID = 1000000001,
    DATA_UNKNOWN_STOCK = 999,
    DATA_MISSING_MENU = 777,
    DATA_UNSIZED = 420,
    DATA_STOCK_RECIPE = 430,
    DATA_ONE_PIECE = 440,
    DATA_EIGHT = 120,
    DATA_DEAD_GROUP = 123,
    DATA_NO_GROUP = 121
};

static char data_json_storage[DATA_JSON_CAP];
static _Alignas(16) unsigned char data_arena_storage[DATA_ARENA_CAP];
static char data_words_storage[DATA_WORDS_CAP];
static char data_rendered_storage[ROWS_TEXT_MAX + 1];

static core_str_t recipes_ask_data_test_echo(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static bool recipes_ask_data_test_clean(const rows_data *data) {
    rows_place found = {0};
    return !rows_data_unnamed(data, &found) && !rows_data_idless(data, &found);
}

static bool recipes_ask_data_test_get_row(const char *arguments, rows_data *data, rows_place *row) {
    call_reply fixed = {0};
    *row = (rows_place){0};
    return recipes_ask_kit_open(RECIPES_TOOL_GET, arguments, &fixed, data) && rows_data_next(data, row);
}

static bool recipes_ask_data_test_col_match(const rows_field *col, const rows_field *want) {
    if (strcmp(col->name, want->name) != 0 || col->shape != want->shape || col->key != want->key) return false;
    if (col->kind != want->kind || col->rank != want->rank || col->class != want->class) return false;
    return strcmp(col->label, want->label) == 0 && col->words_of == want->words_of;
}

static void recipes_ask_data_test_table_shape(ctest_t *test) {
    const rows_table *table = &recipes_ask_product_table;
    CHECK(test, rows_table_sound(table) && rows_table_told(table));
    CHECK_EQ_U64(test, RECIPES_ASK_SHAPE_PRODUCT, 2);
    CHECK_EQ_U64(test, RECIPES_ASK_SHAPE_PART, 3);
    CHECK_EQ_U64(test, RECIPES_ASK_SHAPE_MISSING, 4);
    CHECK_EQ_U64(test, RECIPES_ASK_SHAPE_DRAINED, 5);
    CHECK_EQ_U64(test, table->shape, 2);
    CHECK_EQ_U64(test, table->column_count, 15);
    CHECK_EQ_U64(test, table->list_count, 1);
    CHECK(test, strcmp(table->lists[0].name, "parts") == 0 && table->lists[0].shape == 3 && table->lists[0].parent == 2);
    CHECK(test, rows_table_ids(table, RECIPES_ASK_SHAPE_PRODUCT) && rows_table_ids(table, RECIPES_ASK_SHAPE_PART));
}

static void recipes_ask_data_test_table_columns(ctest_t *test) {
    static const rows_field expected[15] = {
        {.name = "id", .shape = 2, .key = 1, .kind = 2, .rank = 3, .class = 1, .label = "Number"},
        {.name = "name", .shape = 2, .key = 2, .kind = 1, .rank = 1, .class = 1, .label = "Name"},
        {.name = "group", .shape = 2, .key = 3, .kind = 1, .rank = 2, .class = 1, .label = "Category"},
        {.name = "state", .shape = 2, .key = 4, .kind = 10, .rank = 1, .class = 1, .label = "Recipe"},
        {.name = "state_words", .shape = 2, .key = 8, .kind = 1, .rank = 1, .class = 1, .label = "Recipe", .words_of = 4},
        {.name = "size", .shape = 2, .key = 5, .kind = 1, .rank = 2, .class = 1, .label = "Size"},
        {.name = "used_by", .shape = 2, .key = 6, .kind = 5, .rank = 3, .class = 1, .label = "Used by"},
        {.name = "summary", .shape = 2, .key = 7, .kind = 1, .rank = 2, .class = 1, .label = "Recipe"},
        {.name = "id", .shape = 3, .key = 1, .kind = 2, .rank = 3, .class = 1, .label = "Number"},
        {.name = "open", .shape = 3, .key = 2, .kind = 11, .rank = 1, .class = 1, .label = "Open"},
        {.name = "amount", .shape = 3, .key = 3, .kind = 1, .rank = 1, .class = 1, .label = "How much"},
        {.name = "name", .shape = 3, .key = 4, .kind = 1, .rank = 1, .class = 1, .label = "What"},
        {.name = "pack", .shape = 3, .key = 5, .kind = 1, .rank = 3, .class = 1, .label = "Bottle or pack"},
        {.name = "amount_number", .shape = 3, .key = 6, .kind = 1, .rank = 3, .class = 1, .label = "Amount"},
        {.name = "unit", .shape = 3, .key = 7, .kind = 1, .rank = 3, .class = 1, .label = "Unit"},
    };
    const rows_field *cols = recipes_ask_product_table.columns;
    for (size_t index = 0; index < 15; index++) {
        CHECK(test, recipes_ask_data_test_col_match(&cols[index], &expected[index]));
    }
}

static bool recipes_ask_data_test_seed_rich(void) {
    static const recipes_part gin_tonic[] = {{BENCH_GIN, 40000}, {BENCH_TONIC, 100000}, {BENCH_LEMON, 500}};
    static const recipes_part eight_parts[] = {{BENCH_GIN, 1000}, {BENCH_TONIC, 2000}, {BENCH_LEMON, 1000},
                                               {DATA_UNSIZED, 3000}, {DATA_STOCK_RECIPE, 4000},
                                               {DATA_ONE_PIECE, 5000}, {DATA_LINK_ID, 6000}, {DATA_UNKNOWN_STOCK, 7000}};
    static const recipes_part gin_one[] = {{BENCH_GIN, 125}};
    static const recipes_part lemon_one[] = {{BENCH_LEMON, 1000}};
    if (!recipes_ask_bench_reset()) return false;
    bench_item(DATA_UNSIZED, BENCH_GROUP_GIN, "Unsized gin");
    bench_item(DATA_STOCK_RECIPE, BENCH_GROUP_GIN, "House premix");
    bench_item(DATA_ONE_PIECE, BENCH_GROUP_MIXERS, "Single lime");
    bench_size(DATA_ONE_PIECE, RECIPES_UNIT_PIECE, 1000);
    bench_item(DATA_EIGHT, BENCH_GROUP_DRINKS, "Eight parts");
    bench_item(DATA_NO_GROUP, 0, "No group");
    bench_item(DATA_DEAD_GROUP, 95, "Dead group");
    recipes_ask_kit_marked_article(DATA_LINK_ID, 750000, "ZQEIKMARK", "W-75");
    bench_recipe(BENCH_GIN_TONIC, 3, gin_tonic);
    bench_recipe(BENCH_ENTRY, 0, NULL);
    bench_recipe(DATA_EIGHT, 8, eight_parts);
    bench_recipe(DATA_STOCK_RECIPE, 1, gin_one);
    bench_recipe(DATA_MISSING_MENU, 1, lemon_one);
    return bench_menu();
}

static void recipes_ask_data_test_get_full_row(ctest_t *test) {
    static const recipes_ask_kit_cell_want product_want[] = {
        {"id", "101"}, {"name", "Gin tonic"}, {"group", "Long drinks"}, {"state", "recipe"},
        {"size", NULL}, {"used_by", NULL}, {"summary", NULL}};
    static const recipes_ask_kit_cell_want part_want[] = {
        {"id", "410"}, {"open", "product:410"}, {"amount", "0.5 pieces"}, {"name", "Lemon"},
        {"pack", "pack 24 pieces"}, {"amount_number", "0.5"}, {"unit", "piece"}};
    rows_data data;
    rows_place row = {0};
    rows_place part = {0};
    CHECK(test, recipes_ask_data_test_seed_rich());
    CHECK(test, recipes_ask_data_test_get_row("{\"product\":101}", &data, &row));
    CHECK(test, recipes_ask_data_test_clean(&data));
    CHECK_EQ_U64(test, recipes_ask_kit_count_rows(&data), 1);
    CHECK(test, recipes_ask_kit_cells_ok(&data, row, product_want, 7));
    CHECK_EQ_U64(test, recipes_ask_kit_part_count(&data, row), 3);
    CHECK(test, recipes_ask_kit_part_at(&data, row, 2, &part));
    CHECK(test, recipes_ask_kit_cells_ok(&data, part, part_want, 7));
}

static void recipes_ask_data_test_states(ctest_t *test) {
    static const recipes_ask_kit_cell_want stock_want[] = {
        {"state", "stock_item"}, {"size", "bottle 700 ml"}, {"used_by", "3"}};
    static const recipes_ask_kit_cell_want stock_recipe_want[] = {
        {"state", "stock_item"}, {"size", "no size"}, {"used_by", "1"}};
    rows_data data;
    rows_place row = {0};
    CHECK(test, recipes_ask_data_test_seed_rich());
    CHECK(test, recipes_ask_data_test_get_row("{\"product\":201}", &data, &row));
    CHECK(test, recipes_ask_kit_cells_ok(&data, row, stock_want, 3));
    CHECK(test, recipes_ask_data_test_get_row("{\"product\":102}", &data, &row));
    CHECK(test, recipes_ask_kit_text_is(&data, row, "state", "no_recipe_yet"));
    CHECK(test, recipes_ask_data_test_get_row("{\"product\":118}", &data, &row));
    CHECK(test, recipes_ask_kit_text_is(&data, row, "state", "uses_no_stock"));
    CHECK(test, recipes_ask_data_test_get_row("{\"product\":430}", &data, &row));
    CHECK(test, recipes_ask_kit_cells_ok(&data, row, stock_recipe_want, 3));
    CHECK_EQ_U64(test, recipes_ask_kit_part_count(&data, row), 1);
}

static void recipes_ask_data_test_stock_variants(ctest_t *test) {
    static const recipes_ask_kit_cell_want unused_want[] = {
        {"state", "stock_item"}, {"size", "no size"}, {"used_by", "0"}};
    rows_data data;
    rows_place row = {0};
    CHECK(test, recipes_ask_data_test_seed_rich());
    bench_item(450, BENCH_GROUP_GIN, "Unused stock");
    CHECK(test, recipes_ask_bench_preset());
    CHECK(test, recipes_ask_data_test_get_row("{\"product\":450}", &data, &row));
    CHECK(test, recipes_ask_kit_cells_ok(&data, row, unused_want, 3));
    CHECK(test, recipes_ask_data_test_get_row("{\"product\":440}", &data, &row));
    CHECK(test, recipes_ask_kit_text_is(&data, row, "size", "pack 1 piece"));
    CHECK(test, recipes_ask_data_test_get_row("{\"product\":410}", &data, &row));
    CHECK(test, recipes_ask_kit_text_is(&data, row, "size", "pack 24 pieces"));
}

static void recipes_ask_data_test_eight_parts_and_specials(ctest_t *test) {
    static const recipes_ask_kit_cell_want one_want[] = {{"amount", "1 piece"}, {"unit", "piece"}};
    static const recipes_ask_kit_cell_want link_want[] = {
        {"id", "1000000001"}, {"open", NULL}, {"name", "supplier article W-75"},
        {"pack", "bottle 750 ml"}, {"unit", "ml"}};
    static const recipes_ask_kit_cell_want unknown_want[] = {
        {"open", NULL}, {"name", "(no name)"}, {"amount", "7"}, {"pack", "no size"}, {"unit", NULL}};
    rows_data data;
    rows_place row = {0};
    rows_place part = {0};
    CHECK(test, recipes_ask_data_test_seed_rich());
    CHECK(test, recipes_ask_data_test_get_row("{\"product\":120}", &data, &row));
    CHECK(test, recipes_ask_data_test_clean(&data));
    CHECK_EQ_U64(test, recipes_ask_kit_part_count(&data, row), 8);
    CHECK(test, recipes_ask_kit_part_at(&data, row, 2, &part));
    CHECK(test, recipes_ask_kit_cells_ok(&data, part, one_want, 2));
    CHECK(test, recipes_ask_kit_part_at(&data, row, 6, &part));
    CHECK(test, recipes_ask_kit_cells_ok(&data, part, link_want, 5));
    CHECK(test, recipes_ask_kit_part_at(&data, row, 7, &part));
    CHECK(test, recipes_ask_kit_cells_ok(&data, part, unknown_want, 5));
}

static bool recipes_ask_data_test_part_cells(const rows_data *data, rows_place row,
                                             const recipes_ask_kit_cell_want *wants, size_t count) {
    rows_place part = {0};
    return recipes_ask_kit_part_at(data, row, 0, &part) && recipes_ask_kit_cells_ok(data, part, wants, count);
}

static bool recipes_ask_data_test_summary_truncated(const rows_data *data, rows_place *row) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t summary;
    if (!rows_data_next(data, row)) return false;
    summary = rows_data_text(data, *row, core_str_from_cstr("summary"), digits);
    return summary.len > 4u && summary.len <= 200u && memcmp(summary.ptr + summary.len - 4u, " ...", 4u) == 0;
}

static void recipes_ask_data_test_missing_and_removed(ctest_t *test) {
    static const recipes_part part_def[] = {{555, 2000}};
    static const recipes_ask_kit_cell_want absent_want[] = {{"name", "not on the menu"}, {"group", NULL}};
    static const recipes_ask_kit_cell_want back_want[] = {{"name", "Back drink"}, {"group", "no category"}};
    static const recipes_ask_kit_cell_want part_back[] = {{"open", "product:555"}, {"name", "Back stock"}};
    rows_data data;
    rows_place row = {0};
    CHECK(test, recipes_ask_bench_reset());
    bench_recipe(777, 1, part_def);
    CHECK(test, bench_menu());
    CHECK(test, recipes_ask_data_test_get_row("{\"product\":777}", &data, &row));
    CHECK(test, recipes_ask_kit_cells_ok(&data, row, absent_want, 2));
    CHECK(test, recipes_ask_kit_part_open(&data, row, NULL));
    bench_item(777, 95, "Back drink");
    bench_item(555, BENCH_GROUP_GIN, "Back stock");
    CHECK(test, recipes_ask_bench_preset());
    CHECK(test, recipes_ask_data_test_get_row("{\"product\":777}", &data, &row));
    CHECK(test, recipes_ask_kit_cells_ok(&data, row, back_want, 2));
    CHECK(test, recipes_ask_data_test_part_cells(&data, row, part_back, 2));
}

static void recipes_ask_data_test_removed_after(ctest_t *test) {
    static const recipes_part part_def[] = {{555, 2000}};
    static const recipes_ask_kit_cell_want absent_want[] = {{"name", "not on the menu"}, {"group", NULL}};
    rows_data data;
    rows_place row = {0};
    CHECK(test, recipes_ask_bench_reset());
    bench_recipe(777, 1, part_def);
    bench_item(777, BENCH_GROUP_DRINKS, "Temp drink");
    bench_item(555, BENCH_GROUP_GIN, "Temp stock");
    CHECK(test, bench_menu());
    CHECK(test, recipes_ask_data_test_get_row("{\"product\":777}", &data, &row));
    CHECK(test, recipes_ask_kit_text_is(&data, row, "name", "Temp drink"));
    CHECK(test, recipes_ask_kit_part_open(&data, row, "product:555"));
    recipes_ask_bench_book()->item_count = 0;
    CHECK(test, recipes_ask_bench_preset());
    CHECK(test, recipes_ask_data_test_get_row("{\"product\":777}", &data, &row));
    CHECK(test, recipes_ask_kit_cells_ok(&data, row, absent_want, 2));
    CHECK(test, recipes_ask_kit_part_open(&data, row, NULL));
}

static void recipes_ask_data_test_counts_and_offsets(ctest_t *test) {
    CHECK(test, recipes_ask_bench_reset());
    CHECK(test, recipes_ask_kit_empty_list("{}"));
    CHECK(test, recipes_ask_kit_list_expect(1, 1, 0));
    CHECK(test, recipes_ask_kit_list_expect(40, 40, 0));
    CHECK(test, recipes_ask_kit_list_expect(41, 40, 1));
}

static void recipes_ask_data_test_offsets_and_512(ctest_t *test) {
    call_reply fixed = {0};
    rows_data data;
    CHECK(test, recipes_ask_bench_reset());
    recipes_ask_kit_seed_count(41);
    CHECK(test, recipes_ask_bench_preset());
    CHECK(test, recipes_ask_kit_empty_list("{\"offset\":41}"));
    CHECK(test, recipes_ask_kit_empty_list("{\"offset\":42}"));
    CHECK(test, recipes_ask_kit_empty_list("{\"offset\":4294967295}"));
    CHECK(test, recipes_ask_bench_reset());
    recipes_ask_kit_seed_count(RECIPES_KEEP_ITEMS);
    CHECK(test, recipes_ask_bench_preset() && recipes_ask_kit_open(RECIPES_TOOL_LIST, "{}", &fixed, &data));
    CHECK(test, recipes_ask_data_test_clean(&data));
    CHECK_EQ_U64(test, recipes_ask_kit_count_rows(&data), 40);
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, data.bytes}, 2), 472);
}

static bool recipes_ask_data_test_same_ids(const char *arguments) {
    recipes_ask_kit_reply reply = {0};
    core_buf_t buffer;
    rows_data data;
    rows_place row = {0};
    uint32_t text_ids[DATA_IDS_CAP];
    uint32_t text_count = 0;
    uint32_t data_count = 0;
    if (!recipes_ask_kit_send(RECIPES_TOOL_LIST, RECIPES_ASK_KIT_TEXT_CONN, arguments, &reply)) return false;
    if (!core_buf_init(&buffer, data_rendered_storage, sizeof data_rendered_storage)) return false;
    if (rows_render(reply.tail, reply.fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    text_count = recipes_ask_kit_text_ids(core_buf_cstr(&buffer), text_ids, DATA_IDS_CAP);
    if (!recipes_ask_kit_open(RECIPES_TOOL_LIST, arguments, &reply.fixed, &data)) return false;
    while (rows_data_next(&data, &row)) {
        char digits[ROWS_DIGITS_BYTES];
        core_buf_t id_buf;
        if (data_count >= text_count || !core_buf_init(&id_buf, digits, sizeof digits)) return false;
        core_buf_put_u64(&id_buf, text_ids[data_count]);
        if (!core_str_eq(rows_data_text(&data, row, core_str_from_cstr("id"), digits), core_buf_str(&id_buf))) return false;
        data_count++;
    }
    return data_count == text_count;
}

static void recipes_ask_data_test_text_data_agree(ctest_t *test) {
    CHECK(test, recipes_ask_data_test_seed_rich());
    CHECK(test, recipes_ask_data_test_same_ids("{}"));
    CHECK(test, recipes_ask_data_test_same_ids("{\"category\":\"Long drinks\"}"));
    CHECK(test, recipes_ask_data_test_same_ids("{\"category\":7}"));
    CHECK(test, recipes_ask_data_test_same_ids("{\"missing_only\":true}"));
    CHECK(test, recipes_ask_data_test_same_ids("{\"offset\":3}"));
    CHECK(test, recipes_ask_data_test_same_ids("{\"offset\":12}"));
}

static void recipes_ask_data_test_seed_summary_cases(void) {
    static const uint32_t stocks[RECIPES_PARTS_MAX] = {601, 602, 603, 604, 605, 606, 607, 608};
    recipes_part parts[RECIPES_PARTS_MAX];
    bench_category(BENCH_GROUP_GIN, "Stock: Gin");
    bench_category(BENCH_GROUP_DRINKS, "Drinks");
    for (uint32_t index = 0; index < RECIPES_PARTS_MAX; index++) {
        bench_item(stocks[index], BENCH_GROUP_GIN, "Very long stock ingredient name here");
        bench_size(stocks[index], RECIPES_UNIT_ML, 700000);
        parts[index] = (recipes_part){.stock = stocks[index], .amount_milli = 12345};
    }
    bench_item(101, BENCH_GROUP_DRINKS, "Big drink");
    bench_recipe(101, RECIPES_PARTS_MAX, parts);
    bench_item(102, BENCH_GROUP_DRINKS, "Empty");
    bench_recipe(102, 0, NULL);
    bench_item(103, BENCH_GROUP_DRINKS, "Plain");
    bench_recipe(601, 1, parts);
}

static void recipes_ask_data_test_list_summary_and_states(ctest_t *test) {
    static const recipes_ask_kit_cell_want empty_want[] = {{"state", "uses_no_stock"}, {"summary", NULL}};
    static const recipes_ask_kit_cell_want plain_want[] = {{"state", "no_recipe_yet"}, {"summary", NULL}};
    static const recipes_ask_kit_cell_want stock_want[] = {
        {"state", "stock_item"}, {"summary", "12.345 ml Very long stock ingredient name here"}};
    call_reply fixed = {0};
    rows_data data;
    rows_place row = {0};
    CHECK(test, recipes_ask_bench_reset());
    recipes_ask_data_test_seed_summary_cases();
    CHECK(test, recipes_ask_bench_preset() && recipes_ask_kit_open(RECIPES_TOOL_LIST, "{}", &fixed, &data));
    CHECK(test, recipes_ask_data_test_clean(&data));
    CHECK(test, recipes_ask_data_test_summary_truncated(&data, &row));
    CHECK(test, recipes_ask_kit_next_cells(&data, &row, empty_want, 2));
    CHECK(test, recipes_ask_kit_next_cells(&data, &row, plain_want, 2));
    CHECK(test, recipes_ask_kit_next_cells(&data, &row, stock_want, 2));
}

static void recipes_ask_data_test_text_budget_vs_data(ctest_t *test) {
    static const uint32_t stocks[RECIPES_PARTS_MAX] = {601, 602, 603, 604, 605, 606, 607, 608};
    recipes_part parts[RECIPES_PARTS_MAX];
    recipes_ask_kit_reply reply = {0};
    core_buf_t buffer;
    rows_data data;
    uint32_t text_ids[DATA_IDS_CAP];
    CHECK(test, recipes_ask_bench_reset());
    bench_category(BENCH_GROUP_GIN, "Stock: Gin");
    bench_category(BENCH_GROUP_DRINKS, "Long drinks and house specials of the bar");
    for (uint32_t index = 0; index < RECIPES_PARTS_MAX; index++) {
        bench_item(stocks[index], BENCH_GROUP_GIN, "A stock item with a very long name for the budget test");
        bench_size(stocks[index], RECIPES_UNIT_ML, 700000);
        parts[index] = (recipes_part){.stock = stocks[index], .amount_milli = 12345};
    }
    for (uint32_t product = 1000; product < 1060; product++) {
        bench_item(product, BENCH_GROUP_DRINKS, "A cocktail with a very long name for the budget");
        bench_recipe(product, RECIPES_PARTS_MAX, parts);
    }
    CHECK(test, recipes_ask_bench_preset());
    CHECK(test, recipes_ask_kit_send(RECIPES_TOOL_LIST, RECIPES_ASK_KIT_TEXT_CONN, "{\"offset\":8}", &reply));
    CHECK(test, core_buf_init(&buffer, data_rendered_storage, sizeof data_rendered_storage));
    CHECK_EQ_I64(test, rows_render(reply.tail, reply.fixed.bytes, &buffer), ROWS_RENDERED);
    CHECK(test, strstr(core_buf_cstr(&buffer), "More: offset ") != NULL);
    CHECK(test, recipes_ask_kit_text_ids(core_buf_cstr(&buffer), text_ids, DATA_IDS_CAP) < 40u);
    CHECK(test, recipes_ask_kit_open(RECIPES_TOOL_LIST, "{\"offset\":8}", &reply.fixed, &data));
    CHECK_EQ_U64(test, recipes_ask_kit_count_rows(&data), 40);
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0, data.bytes}, 2), 20);
}

static bool recipes_ask_data_test_write_valid(const rows_data *data) {
    core_buf_t json_buf;
    json_writer_t writer;
    rows_words words = {.place = data_words_storage, .capacity = sizeof data_words_storage,
                        .shown = recipes_ask_data_test_echo, .broken = core_str_from_cstr("BROKEN")};
    rows_place row = {0};
    core_arena_t arena;
    const json_value_t *root = NULL;
    size_t offset = 0;
    if (!core_buf_init(&json_buf, data_json_storage, sizeof data_json_storage) || !json_w_init(&writer, &json_buf)) return false;
    json_w_begin_array(&writer);
    while (rows_data_next(data, &row)) {
        if (!rows_data_write(data, row, &words, &writer)) return false;
    }
    json_w_end_array(&writer);
    if (!json_w_done(&writer) || !core_arena_init(&arena, data_arena_storage, sizeof data_arena_storage)) return false;
    return json_parse(&arena, core_buf_str(&json_buf), NULL, (json_output_t){&root, &offset}) == JSON_OK;
}

static bool recipes_ask_data_test_json_has(const char *part) {
    return strstr(data_json_storage, part) != NULL;
}

static void recipes_ask_data_test_hostile_words(ctest_t *test) {
    CHECK(test, recipes_ask_data_test_json_has("\"BROKEN\""));
    CHECK(test, recipes_ask_data_test_json_has("\"Two lines of one\""));
    CHECK(test, recipes_ask_data_test_json_has("Clean before"));
    CHECK(test, recipes_ask_data_test_json_has("Clean after"));
}

static void recipes_ask_data_test_hostile_text(ctest_t *test) {
    static const char hostile_bad[] = "Bad\x01\x1F\xFF\"\\{\n";
    static const char broken_line[] = "Two\nlines\tof one";
    static const char hostile_cyr[] = "ЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖ";
    call_reply fixed = {0};
    rows_data data;
    rows_place row = {0};
    CHECK(test, recipes_ask_bench_reset());
    bench_category(BENCH_GROUP_DRINKS, "Drinks");
    bench_item(101, BENCH_GROUP_DRINKS, "Clean before");
    bench_item(102, BENCH_GROUP_DRINKS, hostile_bad);
    bench_item(103, BENCH_GROUP_DRINKS, hostile_cyr);
    bench_item(104, BENCH_GROUP_DRINKS, "Clean after");
    bench_item(105, BENCH_GROUP_DRINKS, broken_line);
    CHECK(test, recipes_ask_bench_preset() && recipes_ask_kit_open(RECIPES_TOOL_LIST, "{}", &fixed, &data));
    CHECK_EQ_U64(test, recipes_ask_kit_count_rows(&data), 5);
    CHECK(test, recipes_ask_data_test_write_valid(&data));
    recipes_ask_data_test_hostile_words(test);
    CHECK(test, rows_data_next(&data, &row) && recipes_ask_kit_text_is(&data, row, "name", "Clean before"));
}

static void recipes_ask_data_test_nothing_else_leaks(ctest_t *test) {
    static const uint32_t groups[RECIPES_KEEP_GROUPS] = {BENCH_GROUP_DRINKS, DATA_GROUP_EXTRA_TWO,
                                                         DATA_GROUP_EXTRA_THREE, DATA_GROUP_EXTRA_FOUR};
    static const recipes_part part_def[] = {{DATA_LINK_ID, 5000}};
    recipes_ask_kit_reply reply = {0};
    CHECK(test, recipes_ask_bench_reset());
    bench_category(BENCH_GROUP_DRINKS, "Drinks");
    bench_category(DATA_GROUP_EXTRA_TWO, "ZQCATTWO");
    bench_category(DATA_GROUP_EXTRA_THREE, "ZQCATTHREE");
    bench_category(DATA_GROUP_EXTRA_FOUR, "ZQCATFOUR");
    recipes_ask_kit_marked_item(101, 123, groups, "House drink");
    recipes_ask_kit_marked_article(DATA_LINK_ID, 750000, "ZQEIKMARK", "W-75");
    bench_recipe(101, 1, part_def);
    CHECK(test, recipes_ask_bench_preset());
    CHECK(test, recipes_ask_kit_send(RECIPES_TOOL_GET, RECIPES_ASK_KIT_PAGE_CONN, "{\"product\":101}", &reply));
    CHECK(test, !recipes_ask_kit_bytes_hold(reply.tail, reply.fixed.bytes, "ZQCATTWO"));
    CHECK(test, !recipes_ask_kit_bytes_hold(reply.tail, reply.fixed.bytes, "ZQCATTHREE"));
    CHECK(test, !recipes_ask_kit_bytes_hold(reply.tail, reply.fixed.bytes, "ZQCATFOUR"));
    CHECK(test, !recipes_ask_kit_bytes_hold(reply.tail, reply.fixed.bytes, "ZQEIKMARK"));
    CHECK(test, !recipes_ask_kit_bytes_hold(reply.tail, reply.fixed.bytes, "123"));
    CHECK(test, memchr(reply.tail, 123, reply.fixed.bytes) == NULL);
}

static void recipes_ask_data_test_errors_and_writes(ctest_t *test) {
    recipes_ask_kit_reply reply = {0};
    CHECK(test, recipes_ask_data_test_seed_rich());
    CHECK(test, recipes_ask_kit_send(RECIPES_TOOL_GET, RECIPES_ASK_KIT_PAGE_CONN, "{\"product\":999}", &reply));
    CHECK(test, reply.fixed.is_error == 1u && reply.fixed.bytes == 0u && rows_look_why(&reply.fixed) == NULL);
    CHECK(test, recipes_ask_kit_not_yet(RECIPES_TOOL_MISSING, "{\"date\":\"2026-12-05\"}"));
    CHECK(test, recipes_ask_kit_not_yet(RECIPES_TOOL_SET,
                                        "{\"product\":102,\"components\":[{\"stock\":201,\"amount\":10}]}"));
    CHECK_EQ_U64(test, recipes_ask_bench_outputs(), 2);
    CHECK_EQ_U64(test, recipes_ask_bench_output_kind(0), RECIPES_RECIPE_SET);
    CHECK_EQ_I64(test, recipes_ask_bench_fold_outputs(), EVTEST_OK);
    CHECK(test, recipes_book_recipe(bench_kept(), 102) != NULL);
}

CTEST_SUITE("recipes_ask_data",
            {"table_shape", recipes_ask_data_test_table_shape},
            {"table_columns", recipes_ask_data_test_table_columns},
            {"get_full_row", recipes_ask_data_test_get_full_row},
            {"states", recipes_ask_data_test_states},
            {"stock_variants", recipes_ask_data_test_stock_variants},
            {"eight_parts_and_specials", recipes_ask_data_test_eight_parts_and_specials},
            {"missing_and_removed", recipes_ask_data_test_missing_and_removed},
            {"removed_after", recipes_ask_data_test_removed_after},
            {"counts_and_offsets", recipes_ask_data_test_counts_and_offsets},
            {"offsets_and_512", recipes_ask_data_test_offsets_and_512},
            {"text_data_agree", recipes_ask_data_test_text_data_agree},
            {"list_summary_and_states", recipes_ask_data_test_list_summary_and_states},
            {"text_budget_vs_data", recipes_ask_data_test_text_budget_vs_data},
            {"hostile_text", recipes_ask_data_test_hostile_text},
            {"nothing_else_leaks", recipes_ask_data_test_nothing_else_leaks},
            {"errors_and_writes", recipes_ask_data_test_errors_and_writes})
