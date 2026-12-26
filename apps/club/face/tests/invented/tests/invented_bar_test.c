#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/face/tests/invented/invented.h"
#include "apps/club/face/tests/invented/invented_knowhow.h"
#include "apps/club/face/tests/invented/invented_menu.h"
#include "apps/club/face/tests/invented/invented_recipes.h"
#include "apps/club/face/tests/invented/tests/invented_bar_kit.h"
#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "systems/house/knowhow/knowhow_columns/knowhow_columns.h"

static invented_bar_world world;
static char hostile_scratch[257];

static const char CYRILLIC_56[] =
    "\xD0\x94\xD0\xBE\xD0\xBC\xD0\xB0\xD1\x88\xD0\xBD\xD0\xB0"
    "\xD0\xBB\xD0\xB8\xD0\xBC\xD0\xBE\xD0\xBD\xD0\xB0\xD0\xB4"
    "\xD0\xB0\xD1\x81\xD0\xBC\xD0\xB0\xD0\xBB\xD0\xB8\xD0\xBD"
    "\xD0\xB0\xD0\xB8\xD0\xBC\xD0\xB5\xD0\xBD\xD1\x82\xD0\xB0";

static const uint32_t SHORT_RECIPES[8] = {
    INVENTED_PROD_GIN_TONIC, INVENTED_PROD_RUM_COLA, INVENTED_PROD_MOJITO,   INVENTED_PROD_PILSNER,
    INVENTED_PROD_WHEAT,     INVENTED_PROD_STOUT,    INVENTED_PROD_LEMONADE, INVENTED_PROD_TWO_CATS};

static const uint32_t SHORT_ARTICLES[5] = {
    INVENTED_ART_CLOSING, INVENTED_ART_BARREL, INVENTED_ART_OWNERS, INVENTED_ART_ARCHIVED, INVENTED_ART_LONG};

static bool invented_bar_menu_mode_ok(invented_words mode) {
    uint32_t products = mode == INVENTED_EMPTY ? 0u : (mode == INVENTED_FULL ? 40u : 16u);
    uint32_t cats = mode == INVENTED_EMPTY ? 0u : (mode == INVENTED_FULL ? 1u : 6u);
    uint64_t rest = mode == INVENTED_FULL ? 1u : 0u;
    bool prod_ok = invented_bar_ask_products(&world, 1u) &&
                   invented_bar_table_ok(&world, &view_products_list_table, products, rest);
    bool cat_ok = invented_bar_ask_categories(&world) &&
                  invented_bar_table_ok(&world, &view_categories_list_table, cats, 0u);
    return prod_ok && cat_ok;
}

static bool invented_bar_recipe_gets_ok(invented_words mode) {
    static const char *const args[8] = {
        "{\"product\":101}", "{\"product\":102}", "{\"product\":103}", "{\"product\":104}",
        "{\"product\":105}", "{\"product\":106}", "{\"product\":107}", "{\"product\":110}"};
    for (size_t index = 0u; index < 8u; index++) {
        if (!invented_bar_ask_recipes(&world, RECIPES_TOOL_GET, args[index])) {
            return false;
        }
        bool good = mode == INVENTED_EMPTY ? world.reply.fixed.is_error == 1u
                                           : invented_bar_table_ok(&world, &recipes_ask_product_table, 1u, 0u);
        if (!good) {
            return false;
        }
    }
    return true;
}

static bool invented_bar_recipes_mode_ok(invented_words mode) {
    uint32_t rows = mode == INVENTED_EMPTY ? 0u : (mode == INVENTED_FULL ? 40u : 15u);
    uint64_t rest = mode == INVENTED_FULL ? 1u : 0u;
    if (!invented_bar_ask_recipes(&world, RECIPES_TOOL_LIST, "{}") ||
        !invented_bar_table_ok(&world, &recipes_ask_product_table, rows, rest)) {
        return false;
    }
    return mode == INVENTED_FULL || invented_bar_recipe_gets_ok(mode);
}

static bool invented_bar_knowhow_gets_ok(invented_words mode) {
    static const char *const args[5] = {
        "{\"article\":101}", "{\"article\":102}", "{\"article\":103}", "{\"article\":104}", "{\"article\":105}"};
    for (size_t index = 0u; index < 5u; index++) {
        if (!invented_bar_ask_knowhow(&world, KNOWHOW_TOOL_GET, 1u, args[index])) {
            return false;
        }
        bool good = mode == INVENTED_EMPTY ? world.reply.fixed.is_error == 1u
                                           : invented_bar_table_ok(&world, &knowhow_columns_get_table, 1u, 0u);
        if (!good) {
            return false;
        }
    }
    return true;
}

static bool invented_bar_search_ok(void) {
    rows_data data;
    return invented_bar_ask_knowhow(&world, KNOWHOW_TOOL_SEARCH, 1u, "{\"text\":\"bar\"}") &&
           invented_bar_open_table(&world, &knowhow_columns_found_table, &data) &&
           invented_bar_json_valid(&world, &data);
}

static bool invented_bar_knowhow_mode_ok(invented_words mode) {
    uint32_t rows = mode == INVENTED_EMPTY ? 0u : (mode == INVENTED_FULL ? 40u : 4u);
    uint64_t rest = mode == INVENTED_FULL ? 1u : 0u;
    if (!invented_bar_ask_knowhow(&world, KNOWHOW_TOOL_LIST, 1u, "{}") ||
        !invented_bar_table_ok(&world, &knowhow_columns_list_table, rows, rest) || !invented_bar_search_ok()) {
        return false;
    }
    return mode == INVENTED_FULL || invented_bar_knowhow_gets_ok(mode);
}

static void invented_bar_test_all_words_pages(ctest_t *test) {
    static const invented_words modes[5] = {
        INVENTED_SHORT, INVENTED_LONG, INVENTED_HOSTILE, INVENTED_EMPTY, INVENTED_FULL};
    for (size_t index = 0u; index < 5u; index++) {
        CHECK(test, invented_bar_load_all(&world, modes[index]));
        CHECK(test, invented_bar_menu_mode_ok(modes[index]));
        CHECK(test, invented_bar_recipes_mode_ok(modes[index]));
        CHECK(test, invented_bar_knowhow_mode_ok(modes[index]));
    }
}

static void invented_bar_test_menu_special_cells(ctest_t *test) {
    static const invented_bar_cell_want product_wants[13] = {
        {"106", "sale", "not_on_sale"}, {"106", "sale_words", "Not on sale now"},
        {"107", "sync", "refused"}, {"107", "sync_words", "Refused by the till"},
        {"107", "why", "Price blocked by till"},
        {"new-12", "sync", "not_yet"}, {"new-12", "sync_words", "Not in the till yet"},
        {"108", "price", "0.00"}, {"110", "groups", "Long drinks, Beer"},
        {"110", "group_id", "10"}, {"109", "name", CYRILLIC_56},
        {"111", "groups", "group 50"}, {"111", "group_id", "50"}};
    static const invented_bar_cell_want category_wants[3] = {
        {"40", "name", "Snacks"}, {"40", "on_sale", "0"}, {"40", "retired", "0"}};
    rows_data data;
    CHECK(test, invented_bar_load_all(&world, INVENTED_SHORT));
    CHECK(test, invented_bar_ask_products(&world, 1u));
    CHECK(test, invented_bar_open_table(&world, &view_products_list_table, &data));
    CHECK(test, invented_bar_expect_cells(&data, product_wants, 13u));
    CHECK_EQ_U64(test, strlen(CYRILLIC_56), 56u);
    CHECK(test, invented_bar_ask_categories(&world));
    CHECK(test, invented_bar_open_table(&world, &view_categories_list_table, &data));
    CHECK(test, invented_bar_expect_cells(&data, category_wants, 3u));
}

static void invented_bar_test_menu_excludes_retired(ctest_t *test) {
    rows_data data;
    rows_place row = {0};
    CHECK(test, invented_bar_load_all(&world, INVENTED_SHORT));
    CHECK(test, invented_bar_ask_products(&world, 0u));
    CHECK(test, invented_bar_open_table(&world, &view_products_list_table, &data));
    CHECK_EQ_U64(test, invented_bar_count_rows(&data), 13u);
    CHECK(test, !invented_bar_find_row(&data, "106", &row));
}

static bool invented_bar_mojito_parts_ok(void) {
    rows_data data;
    rows_place row = {0};
    rows_place part = {0};
    if (!invented_bar_ask_recipes(&world, RECIPES_TOOL_GET, "{\"product\":103}") ||
        !invented_bar_open_table(&world, &recipes_ask_product_table, &data) ||
        !invented_bar_find_row(&data, "103", &row)) {
        return false;
    }
    return invented_bar_count_subrows(&data, row, RECIPES_ASK_SHAPE_PART) == 8u &&
           invented_bar_subrow_at(&data, row, (invented_bar_subrow_query){5u, RECIPES_ASK_SHAPE_PART, 0u}, &part) &&
           invented_bar_cell_eq(&data, part, "id", "506") && invented_bar_cell_eq(&data, part, "name", "(no name)");
}

static bool invented_bar_recipes_special_ok(void) {
    static const invented_bar_cell_want list_wants[5] = {
        {"108", "state", "no_recipe_yet"}, {"108", "state_words", "No recipe yet"},
        {"110", "state", "uses_no_stock"}, {"110", "state_words", "Uses no stock"},
        {"505", "size", "no size"}};
    rows_data data;
    rows_place row = {0};
    if (!invented_bar_ask_recipes(&world, RECIPES_TOOL_LIST, "{}") ||
        !invented_bar_open_table(&world, &recipes_ask_product_table, &data)) {
        return false;
    }
    if (invented_bar_find_row(&data, "106", &row) || !invented_bar_expect_cells(&data, list_wants, 5u)) {
        return false;
    }
    return invented_bar_mojito_parts_ok();
}

static void invented_bar_test_recipes_special_cells(ctest_t *test) {
    static const invented_bar_cell_want retired[2] = {
        {"106", "state", "recipe"}, {"106", "state_words", "Recipe"}};
    rows_data data;
    CHECK(test, invented_bar_load_all(&world, INVENTED_SHORT));
    CHECK(test, invented_bar_recipes_special_ok());
    CHECK(test, invented_bar_ask_recipes(&world, RECIPES_TOOL_GET, "{\"product\":106}"));
    CHECK(test, invented_bar_open_table(&world, &recipes_ask_product_table, &data));
    CHECK(test, invented_bar_expect_cells(&data, retired, 2u));
}

static bool invented_bar_knowhow_staff_ok(void) {
    static const invented_bar_cell_want staff_wants[8] = {
        {"101", "for_whom", "everyone"}, {"101", "check", "checked"}, {"101", "check_words", "Checked"},
        {"101", "read", "read"}, {"101", "read_words", "Read"}, {"102", "for_whom", "the bar"},
        {"102", "check", "not_checked"}, {"102", "check_words", "Not checked for 180 days"}};
    static const invented_bar_cell_want four_wants[2] = {
        {"101", "read", "must_read"}, {"101", "read_words", "Must read"}};
    rows_data data;
    if (!invented_bar_ask_knowhow(&world, KNOWHOW_TOOL_LIST, 2u, "{}") ||
        !invented_bar_open_table(&world, &knowhow_columns_list_table, &data) ||
        invented_bar_count_rows(&data) != 3u || !invented_bar_expect_cells(&data, staff_wants, 8u)) {
        return false;
    }
    return invented_bar_ask_knowhow(&world, KNOWHOW_TOOL_LIST, 4u, "{}") &&
           invented_bar_open_table(&world, &knowhow_columns_list_table, &data) &&
           invented_bar_expect_cells(&data, four_wants, 2u);
}

static bool invented_bar_knowhow_sizes_ok(void) {
    knowhow_keep_parts parts = {0};
    const knowhow_keep_article *closing = knowhow_keep_find(&world.book, INVENTED_ART_CLOSING);
    const knowhow_keep_article *guide = knowhow_keep_find(&world.book, INVENTED_ART_LONG);
    if (closing == NULL || guide == NULL) {
        return false;
    }
    if (!knowhow_keep_text_of(&world.text, INVENTED_ART_CLOSING, knowhow_keep_latest(closing), &parts) ||
        invented_bar_count_lines(parts.parts[KNOWHOW_PART_STEPS]) != 6u) {
        return false;
    }
    return knowhow_keep_text_of(&world.text, INVENTED_ART_LONG, knowhow_keep_latest(guide), &parts) &&
           parts.parts[KNOWHOW_PART_BODY].len >= 8500u && parts.parts[KNOWHOW_PART_BODY].len <= 9500u;
}

static bool invented_bar_knowhow_owner_and_sizes_ok(void) {
    static const invented_bar_cell_want archived[3] = {
        {"104", "state", "archived"}, {"104", "state_words", "Archived"}, {"104", "check", NULL}};
    static const invented_bar_cell_want readers[1] = {{"101", "readers", "Bar Example"}};
    rows_data data;
    if (!invented_bar_ask_knowhow(&world, KNOWHOW_TOOL_LIST, 1u, "{\"archived\":true}") ||
        !invented_bar_table_ok(&world, &knowhow_columns_list_table, 1u, 0u)) {
        return false;
    }
    if (!invented_bar_ask_knowhow(&world, KNOWHOW_TOOL_GET, 1u, "{\"article\":104}") ||
        !invented_bar_open_table(&world, &knowhow_columns_get_table, &data) ||
        !invented_bar_expect_cells(&data, archived, 3u)) {
        return false;
    }
    if (!invented_bar_ask_knowhow(&world, KNOWHOW_TOOL_GET, 1u, "{\"article\":101}") ||
        !invented_bar_open_table(&world, &knowhow_columns_get_table, &data) ||
        !invented_bar_expect_cells(&data, readers, 1u)) {
        return false;
    }
    return invented_bar_knowhow_sizes_ok();
}

static void invented_bar_test_knowhow_special_cells(ctest_t *test) {
    CHECK(test, invented_bar_load_all(&world, INVENTED_SHORT));
    CHECK(test, invented_bar_knowhow_staff_ok());
    CHECK(test, invented_bar_knowhow_owner_and_sizes_ok());
}

static bool invented_bar_staff_sees_no_owners(void) {
    static const char *const gets[5] = {
        "{\"article\":101}", "{\"article\":102}", "{\"article\":103}", "{\"article\":104}", "{\"article\":105}"};
    bool ok_list = invented_bar_ask_knowhow(&world, KNOWHOW_TOOL_LIST, 2u, "{}") &&
                   invented_bar_reply_hides(&world.reply, "MARKED_OWNERS", "103");
    bool ok_search = invented_bar_ask_knowhow(&world, KNOWHOW_TOOL_SEARCH, 2u, "{\"text\":\"MARKED_OWNERS\"}") &&
                     invented_bar_reply_hides(&world.reply, "MARKED_OWNERS", "103");
    if (!ok_list || !ok_search) {
        return false;
    }
    for (size_t index = 0u; index < 5u; index++) {
        if (!invented_bar_ask_knowhow(&world, KNOWHOW_TOOL_GET, 2u, gets[index]) ||
            !invented_bar_reply_hides(&world.reply, "MARKED_OWNERS", "103")) {
            return false;
        }
    }
    return true;
}

static bool invented_bar_owner_sees_marked(void) {
    rows_data data;
    rows_place row = {0};
    bool link_ok = invented_bar_ask_knowhow(&world, KNOWHOW_TOOL_GET, 1u, "{\"article\":102}") &&
                   invented_bar_bytes_contain(world.reply.raw, world.reply.raw_bytes, "MARKED_OWNERS") &&
                   invented_bar_bytes_contain(world.reply.raw, world.reply.raw_bytes, "103");
    bool search_ok = invented_bar_ask_knowhow(&world, KNOWHOW_TOOL_SEARCH, 1u, "{\"text\":\"MARKED_OWNERS\"}") &&
                     invented_bar_open_table(&world, &knowhow_columns_found_table, &data) &&
                     invented_bar_count_rows(&data) == 1u && invented_bar_find_row(&data, "103", &row);
    return link_ok && search_ok;
}

static void invented_bar_test_knowhow_owners_and_reader(ctest_t *test) {
    CHECK(test, invented_bar_load_all(&world, INVENTED_SHORT));
    CHECK(test, invented_bar_staff_sees_no_owners());
    CHECK(test, invented_bar_owner_sees_marked());
    CHECK(test, !invented_bar_bytes_contain((const unsigned char *)&world.book, sizeof world.book, "MARKED_READER"));
    CHECK(test, !invented_bar_bytes_contain((const unsigned char *)&world.text, sizeof world.text, "MARKED_READER"));
    CHECK(test,
          !invented_bar_bytes_contain((const unsigned char *)&world.receipts, sizeof world.receipts, "MARKED_READER"));
}

static bool invented_bar_recipe_refs_sound(uint32_t product) {
    const trade_drain_recipe *recipe = recipes_book_recipe(&world.recipes, product);
    if (items_key_of_pos_id(&world.menu, product) == 0u || recipe == NULL) {
        return false;
    }
    for (uint8_t part = 0u; part < recipe->count; part++) {
        uint32_t stock = recipe->parts[part].stock;
        const recipes_item *item = recipes_book_item(&world.recipes, stock);
        bool allowed_missing =
            stock == INVENTED_STOCK_REMOVED || stock == INVENTED_STOCK_EXTRA_ONE || stock == INVENTED_STOCK_EXTRA_TWO;
        if (!allowed_missing && (item == NULL || !recipes_book_is_stock(&world.recipes, item))) {
            return false;
        }
    }
    return true;
}

static bool invented_bar_article_links_sound(uint32_t article_id) {
    const knowhow_keep_article *article = knowhow_keep_find(&world.book, article_id);
    if (article == NULL) {
        return false;
    }
    for (uint32_t link = 0u; link < knowhow_keep_links(article); link++) {
        if (knowhow_keep_find(&world.book, article->marks.links[link]) == NULL) {
            return false;
        }
    }
    return true;
}

static void invented_bar_test_links_and_recipe_numbers(ctest_t *test) {
    CHECK(test, invented_bar_load_all(&world, INVENTED_SHORT));
    for (size_t index = 0u; index < 8u; index++) {
        CHECK(test, invented_bar_recipe_refs_sound(SHORT_RECIPES[index]));
    }
    for (size_t index = 0u; index < 5u; index++) {
        CHECK(test, invented_bar_article_links_sound(SHORT_ARTICLES[index]));
    }
}

static void invented_bar_hostile_mark(const char *text, size_t capacity, bool seen[INVENTED_HOSTILES]) {
    core_buf_t room;
    size_t length = 0u;
    size_t bound = capacity < sizeof hostile_scratch ? capacity : sizeof hostile_scratch - 1u;
    while (length < capacity && text[length] != '\0') {
        length++;
    }
    for (uint32_t number = 1u; number <= INVENTED_HOSTILES; number++) {
        core_str_t wanted;
        if (!core_buf_init(&room, hostile_scratch, sizeof hostile_scratch)) {
            return;
        }
        wanted = invented_hostile(number, bound & UINT32_MAX, &room);
        if (wanted.len == length && memcmp(wanted.ptr, text, length) == 0) {
            seen[number - 1u] = true;
            return;
        }
    }
}

static uint32_t invented_bar_count_seen(const bool seen[INVENTED_HOSTILES]) {
    uint32_t total = 0u;
    for (uint32_t index = 0u; index < INVENTED_HOSTILES; index++) {
        total += seen[index] ? 1u : 0u;
    }
    return total;
}

static uint32_t invented_bar_scan_menu_hostile(void) {
    bool seen[INVENTED_HOSTILES] = {false};
    for (uint32_t slot = 0u; slot < POS_GROUPS_CAP; slot++) {
        if (world.menu.groups[slot].group != 0u) {
            invented_bar_hostile_mark(world.menu.groups[slot].name, POS_NAME_BYTES, seen);
            invented_bar_hostile_mark(world.menu.categories.entries[slot].stand_name, POS_STAND_BYTES, seen);
        }
    }
    for (uint32_t slot = 0u; slot < POS_ITEMS_CAP; slot++) {
        if (world.menu.items[slot].key != 0u) {
            invented_bar_hostile_mark(world.menu.items[slot].name, POS_NAME_BYTES, seen);
        }
    }
    for (uint32_t slot = 0u; slot < POS_CHANGES_CAP; slot++) {
        if (world.menu.changes[slot].change != 0u) {
            invented_bar_hostile_mark(world.menu.changes[slot].name, POS_NAME_BYTES, seen);
            invented_bar_hostile_mark(world.menu.changes[slot].reason, POS_REASON_BYTES, seen);
        }
    }
    return invented_bar_count_seen(seen);
}

static void invented_bar_test_hostile_menu(ctest_t *test) {
    static const invented_bar_cell_want wants[2] = {{"108", "price", "0.00"}, {"108", "group_id", "30"}};
    rows_data data;
    CHECK(test, invented_bar_load_all(&world, INVENTED_HOSTILE));
    CHECK_EQ_U64(test, invented_bar_scan_menu_hostile(), 20u);
    CHECK(test, invented_bar_ask_products(&world, 1u));
    CHECK(test, invented_bar_open_table(&world, &view_products_list_table, &data));
    CHECK(test, invented_bar_expect_cells(&data, wants, 2u));
    CHECK(test, invented_bar_json_valid(&world, &data));
}

static void invented_bar_test_hostile_recipes(ctest_t *test) {
    bool seen[INVENTED_HOSTILES] = {false};
    static const invented_bar_cell_want wants[2] = {
        {"110", "state", "uses_no_stock"}, {"110", "state_words", "Uses no stock"}};
    rows_data data;
    CHECK(test, invented_bar_load_all(&world, INVENTED_HOSTILE));
    for (uint32_t index = 0u; index < world.recipes.item_count; index++) {
        invented_bar_hostile_mark(world.recipes.items[index].name, RECIPES_KEEP_NAME_BYTES - 1u, seen);
    }
    for (uint32_t index = 0u; index < world.recipes.category_count; index++) {
        invented_bar_hostile_mark(world.recipes.categories[index].name, RECIPES_KEEP_NAME_BYTES - 1u, seen);
    }
    CHECK_EQ_U64(test, invented_bar_count_seen(seen), 18u);
    CHECK(test, invented_bar_ask_recipes(&world, RECIPES_TOOL_LIST, "{}"));
    CHECK(test, invented_bar_open_table(&world, &recipes_ask_product_table, &data));
    CHECK(test, invented_bar_expect_cells(&data, wants, 2u));
    CHECK(test, invented_bar_json_valid(&world, &data));
}

static void invented_bar_test_hostile_knowhow(ctest_t *test) {
    bool seen[INVENTED_HOSTILES] = {false};
    static const invented_bar_cell_want wants[2] = {
        {"103", "access", "owners_only"}, {"103", "access_words", "Owners only"}};
    rows_data data;
    CHECK(test, invented_bar_load_all(&world, INVENTED_HOSTILE));
    for (uint32_t index = 0u; index < world.book.count; index++) {
        const knowhow_keep_article *article = &world.book.articles[index];
        knowhow_keep_parts parts = {0};
        CHECK(test, knowhow_keep_text_of(&world.text, article->article, knowhow_keep_latest(article), &parts));
        invented_bar_hostile_mark(parts.parts[0].ptr, parts.parts[0].len, seen);
        invented_bar_hostile_mark(parts.parts[1].ptr, parts.parts[1].len, seen);
        invented_bar_hostile_mark(parts.parts[2].ptr, parts.parts[2].len, seen);
        invented_bar_hostile_mark(parts.parts[3].ptr, parts.parts[3].len, seen);
    }
    CHECK_EQ_U64(test, invented_bar_count_seen(seen), 19u);
    CHECK(test, invented_bar_ask_knowhow(&world, KNOWHOW_TOOL_LIST, 1u, "{}"));
    CHECK(test, invented_bar_open_table(&world, &knowhow_columns_list_table, &data));
    CHECK(test, invented_bar_expect_cells(&data, wants, 2u));
    CHECK(test, invented_bar_json_valid(&world, &data));
}

static bool invented_bar_fill_all_target(invented_words words, bool copy) {
    invented_knowhow_stores stores = copy ? invented_bar_copy_stores(&world) : invented_bar_stores(&world);
    items_menu *menu = copy ? &world.menu_copy : &world.menu;
    recipes_book *recipes = copy ? &world.recipes_copy : &world.recipes;
    return invented_menu_fill(words, menu) && invented_recipes_fill(words, recipes) &&
           invented_knowhow_fill(words, &stores);
}

static void invented_bar_test_refill_determinism(ctest_t *test) {
    CHECK(test, invented_bar_fill_all_target(INVENTED_FULL, false));
    CHECK(test, invented_bar_fill_all_target(INVENTED_SHORT, false));
    CHECK(test, invented_bar_fill_all_target(INVENTED_SHORT, true));
    CHECK(test, invented_bar_stores_match_copy(&world));
    CHECK(test, invented_bar_fill_all_target(INVENTED_FULL, false));
    CHECK(test, invented_bar_fill_all_target(INVENTED_EMPTY, false));
    CHECK_EQ_U64(test, world.menu.n_items + world.recipes.item_count + world.book.count, 0u);
}

static bool invented_bar_rejects_bad_calls(void) {
    invented_knowhow_stores stores = invented_bar_stores(&world);
    invented_knowhow_stores bad = {&world.book, NULL, &world.receipts};
    invented_words unknown = (invented_words)99;
    bool null_bad = !invented_menu_fill(INVENTED_SHORT, NULL) && !invented_recipes_fill(INVENTED_SHORT, NULL) &&
                    !invented_knowhow_fill(INVENTED_SHORT, NULL) && !invented_knowhow_fill(INVENTED_SHORT, &bad);
    bool word_bad = !invented_menu_fill(unknown, &world.menu) && !invented_recipes_fill(unknown, &world.recipes) &&
                    !invented_knowhow_fill(unknown, &stores);
    return null_bad && word_bad;
}

static void invented_bar_test_null_and_unknown_words(ctest_t *test) {
    CHECK(test, invented_bar_fill_all_target(INVENTED_SHORT, false));
    CHECK(test, invented_bar_fill_all_target(INVENTED_SHORT, true));
    CHECK(test, invented_bar_rejects_bad_calls());
    CHECK(test, invented_bar_stores_match_copy(&world));
}

static void invented_bar_test_zero_refusals(ctest_t *test) {
    CHECK(test, invented_bar_load_all(&world, INVENTED_SHORT));
    CHECK_EQ_U64(test, world.menu.n_unapplied, 0u);
    CHECK_EQ_U64(test, world.recipes.refused + world.recipes.recipes_full + world.recipes.sizes_full +
                           world.recipes.menu_full,
                 0u);
    CHECK_EQ_U64(test, world.book.unapplied + world.text.dropped + world.receipts.unapplied, 0u);
}

CTEST_SUITE("invented_bar",
            {"all_words_pages", invented_bar_test_all_words_pages},
            {"menu_special_cells", invented_bar_test_menu_special_cells},
            {"menu_excludes_retired", invented_bar_test_menu_excludes_retired},
            {"recipes_special_cells", invented_bar_test_recipes_special_cells},
            {"knowhow_special_cells", invented_bar_test_knowhow_special_cells},
            {"knowhow_owners_and_reader", invented_bar_test_knowhow_owners_and_reader},
            {"links_and_recipe_numbers", invented_bar_test_links_and_recipe_numbers},
            {"hostile_menu", invented_bar_test_hostile_menu},
            {"hostile_recipes", invented_bar_test_hostile_recipes},
            {"hostile_knowhow", invented_bar_test_hostile_knowhow},
            {"refill_determinism", invented_bar_test_refill_determinism},
            {"null_and_unknown_words", invented_bar_test_null_and_unknown_words},
            {"zero_refusals", invented_bar_test_zero_refusals})
