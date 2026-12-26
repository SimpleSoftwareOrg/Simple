#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/recipes/recipes_keep/tests/recipes_keep_kit.h"

static const uint32_t gin_group[] = {7};
static const uint32_t two_groups[] = {3, 7};

static void t_the_book_is_pinned_by_value(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(recipes_book), 133928);
    CHECK_EQ_U64(test, RECIPES_KEEP_RECIPES, 512);
    CHECK_EQ_U64(test, RECIPES_KEEP_SIZES, 256);
    CHECK_EQ_U64(test, RECIPES_KEEP_ITEMS, 512);
    CHECK_EQ_U64(test, RECIPES_KEEP_CATEGORIES, 64);
    CHECK_EQ_U64(test, RECIPES_KEEP_LINKS, 512);
    CHECK_EQ_STR(test, recipes_keep_module.name, "recipes.keep");
    CHECK_EQ_STR(test, recipes_keep_module.selectors[0].name, "recipes.book");
    CHECK_EQ_U64(test, recipes_keep_module.selectors[0].fold_count, 7);
    CHECK_EQ_U64(test, recipes_keep_module.slot_count, 1);
}

static void t_the_menu_copy_keeps_items_sorted_with_names_and_groups(ctest_t *test) {
    recipes_book *book = keep_reset();
    keep_item(305, 1, gin_group, 0);
    keep_item(201, 2, two_groups, 0);
    keep_item(101, 0, NULL, 1);
    keep_name(201, "House gin");
    keep_name(999, "Nobody");
    CHECK_EQ_U64(test, book->item_count, 3);
    CHECK(test, keep_sorted(book));
    CHECK_EQ_U64(test, book->items[0].pos_id, 101);
    CHECK_EQ_U64(test, book->items[0].status, 1);
    CHECK_EQ_U64(test, book->items[1].group_count, 2);
    CHECK_EQ_U64(test, book->items[1].groups[1], 7);
    CHECK_EQ_STR(test, book->items[1].name, "House gin");
    CHECK(test, recipes_book_item(book, 999) == NULL);
    CHECK(test, recipes_book_item(book, 0) == NULL);
    keep_item(201, 1, gin_group, 0);
    CHECK_EQ_U64(test, book->item_count, 3);
    CHECK_EQ_U64(test, book->items[1].groups[1], 0);
    CHECK_EQ_STR(test, book->items[1].name, "House gin");
}

static void t_a_full_name_is_cut_and_ended(ctest_t *test) {
    char name[60];
    recipes_book *book = keep_reset();
    memset(name, 'n', sizeof name);
    name[sizeof name - 1u] = 0;
    keep_item(5, 0, NULL, 0);
    keep_name(5, name);
    CHECK_EQ_U64(test, strlen(book->items[0].name), 55);
}

static void t_a_full_name_ends_on_a_whole_letter(ctest_t *test) {
    recipes_book *book = keep_reset();
    keep_item(5, 0, NULL, 0);
    keep_name(5, "ЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖ");
    CHECK_EQ_STR(test, book->items[0].name, "ЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖ");
    keep_category(7, "ЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖ");
    CHECK_EQ_STR(test, recipes_book_category(book, 7)->name, "ЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖ");
}

static void t_stock_items_are_in_a_stock_category(ctest_t *test) {
    recipes_book *book = keep_reset();
    keep_category(7, "Stock: Gin");
    keep_category(3, "Long drinks");
    keep_category(9, "Stock:Gin");
    keep_item(201, 2, two_groups, 0);
    keep_item(101, 1, &two_groups[0], 0);
    keep_item(102, 1, (const uint32_t[]){9}, 0);
    CHECK(test, recipes_book_is_stock(book, recipes_book_item(book, 201)));
    CHECK(test, !recipes_book_is_stock(book, recipes_book_item(book, 101)));
    CHECK(test, !recipes_book_is_stock(book, recipes_book_item(book, 102)));
    CHECK_EQ_STR(test, recipes_book_category(book, 7)->name, "Stock: Gin");
    CHECK(test, recipes_book_category(book, 0) == NULL);
}

static void t_recipes_are_set_replaced_and_dropped_in_product_order(ctest_t *test) {
    static const recipes_part two[] = {{201, 40000}, {305, 100000}};
    recipes_book *book = keep_reset();
    keep_recipe(102, 2, two);
    keep_recipe(101, 1, two);
    keep_recipe(118, 0, NULL);
    CHECK_EQ_U64(test, book->recipe_count, 3);
    CHECK(test, keep_sorted(book) && keep_drainable(book));
    CHECK_EQ_U64(test, recipes_book_recipe(book, 102)->parts[1].amount_milli, 100000);
    keep_recipe(102, 1, &two[1]);
    CHECK_EQ_U64(test, recipes_book_recipe(book, 102)->count, 1);
    CHECK_EQ_U64(test, recipes_book_recipe(book, 102)->parts[0].stock, 305);
    CHECK_EQ_U64(test, recipes_book_recipe(book, 102)->parts[1].stock, 0);
    CHECK_EQ_U64(test, recipes_book_users(book, 305), 1);
    CHECK_EQ_U64(test, recipes_book_users(book, 201), 1);
    keep_drop(101);
    keep_drop(999);
    CHECK_EQ_U64(test, book->recipe_count, 2);
    CHECK(test, recipes_book_recipe(book, 101) == NULL);
    CHECK_EQ_U64(test, book->recipes[1].product, 118);
    CHECK_EQ_U64(test, book->recipes[2].product, 0);
}

static void t_a_bad_recipe_is_counted_and_not_kept(ctest_t *test) {
    static const recipes_part twice[] = {{201, 40000}, {201, 1000}};
    static const recipes_part zero[] = {{0, 40000}};
    static const recipes_part empty[] = {{201, 0}};
    static const recipes_part large[] = {{201, 10000001}};
    static const recipes_part nine[9] = {{1, 1}, {2, 1}, {3, 1}, {4, 1}, {5, 1}, {6, 1}, {7, 1}, {8, 1}, {9, 1}};
    recipes_book *book = keep_reset();
    keep_recipe(101, 2, twice);
    keep_recipe(101, 1, zero);
    keep_recipe(101, 1, empty);
    keep_recipe(101, 1, large);
    keep_recipe(0, 0, NULL);
    keep_recipe_bytes(101, 2, twice, 8);
    keep_recipe_bytes(101, 9, nine, 72);
    CHECK_EQ_U64(test, book->refused, 7);
    CHECK_EQ_U64(test, book->recipe_count, 0);
    keep_recipe(101, 1, &large[0]);
    CHECK_EQ_U64(test, book->refused, 8);
    keep_recipe(101, 1, (const recipes_part[]){{201, 10000000}});
    CHECK_EQ_U64(test, book->recipe_count, 1);
}

static void t_a_full_book_counts_what_it_could_not_keep(ctest_t *test) {
    recipes_book *book = keep_reset();
    for (uint32_t product = 1; product <= RECIPES_KEEP_RECIPES + 2u; product++) keep_recipe(product, 0, NULL);
    for (uint32_t stock = 1; stock <= RECIPES_KEEP_SIZES + 1u; stock++) keep_size(stock, 1, 700000);
    for (uint32_t item = 1; item <= RECIPES_KEEP_ITEMS + 3u; item++) keep_item(item, 0, NULL, 0);
    for (uint32_t group = 1; group <= RECIPES_KEEP_CATEGORIES + 1u; group++) keep_category(group, "Stock: X");
    CHECK_EQ_U64(test, book->recipe_count, 512);
    CHECK_EQ_U64(test, book->recipes_full, 2);
    CHECK_EQ_U64(test, book->size_count, 256);
    CHECK_EQ_U64(test, book->sizes_full, 1);
    CHECK_EQ_U64(test, book->item_count, 512);
    CHECK_EQ_U64(test, book->category_count, 64);
    CHECK_EQ_U64(test, book->menu_full, 4);
    keep_recipe(512, 1, (const recipes_part[]){{3, 1000}});
    CHECK_EQ_U64(test, recipes_book_recipe(book, 512)->count, 1);
    CHECK(test, keep_sorted(book) && keep_drainable(book));
}

static void t_sizes_are_kept_by_stock_and_checked(ctest_t *test) {
    recipes_book *book = keep_reset();
    keep_size(410, 2, 24000);
    keep_size(201, 1, 700000);
    keep_size(201, 1, 750000);
    keep_size(305, 3, 1000);
    keep_size(305, 1, 0);
    keep_size(305, 1, 100000001);
    keep_size(0, 1, 1000);
    CHECK_EQ_U64(test, book->size_count, 2);
    CHECK_EQ_U64(test, book->refused, 4);
    CHECK_EQ_U64(test, recipes_book_size(book, 201)->size_milli, 750000);
    CHECK_EQ_U64(test, recipes_book_size(book, 410)->unit, 2);
    CHECK(test, recipes_book_size(book, 305) == NULL);
    keep_size(305, 1, 100000000);
    CHECK_EQ_U64(test, book->size_count, 3);
    CHECK(test, keep_sorted(book));
}

static void t_counts_beyond_the_tables_are_read_as_full(ctest_t *test) {
    recipes_book *book = keep_reset();
    keep_recipe(7, 0, NULL);
    book->recipe_count = UINT32_MAX;
    book->item_count = UINT32_MAX;
    CHECK(test, recipes_book_recipe(book, 7) == NULL);
    CHECK(test, recipes_book_item(book, 7) == NULL);
    keep_recipe(8, 0, NULL);
    CHECK_EQ_U64(test, book->recipes_full, 1);
    CHECK_EQ_U64(test, recipes_book_users(book, 1), 0);
}

static void t_a_piece_article_links_its_product(ctest_t *test) {
    recipes_book *book = keep_reset();
    keep_article("B-07", SUPPLY_UNIT_PIECE, 24000, 601);
    keep_article("B-08", SUPPLY_UNIT_PIECE, 12000, 602);
    keep_article("G-01", SUPPLY_UNIT_ML, 700000, 603);
    keep_article("W-01", SUPPLY_UNIT_PIECE, 6000, 0);
    CHECK_EQ_U64(test, book->link_count, 2);
    CHECK(test, recipes_book_link(book, 601) != NULL && recipes_book_link(book, 601)->pack_milli == 24000);
    CHECK(test, recipes_book_link(book, 603) == NULL && recipes_book_link(book, 0) == NULL);
    keep_article("B-07", SUPPLY_UNIT_PIECE, 20000, 604);
    CHECK_EQ_U64(test, book->link_count, 2);
    CHECK(test, recipes_book_link(book, 601) == NULL && recipes_book_link(book, 604)->pack_milli == 20000);
    keep_article("B-07", SUPPLY_UNIT_PIECE, 20000, 0);
    keep_article("B-08", SUPPLY_UNIT_ML, 500000, 602);
    CHECK_EQ_U64(test, book->link_count, 0);
    CHECK_EQ_U64(test, book->links[0].stock + book->links[1].stock, 0);
}

static void t_a_link_keeps_the_newest_name_of_its_article(ctest_t *test) {
    recipes_book *book = keep_reset();
    keep_named_article("B-07", 601, "House beer, case of 24");
    keep_named_article("B-08", 602, "House cider");
    CHECK_EQ_STR(test, recipes_book_link(book, 601)->name, "House beer, case of 24");
    CHECK_EQ_STR(test, recipes_book_link(book, 602)->name, "House cider");
    keep_named_article("B-07", 601, "Beer");
    CHECK_EQ_STR(test, recipes_book_link(book, 601)->name, "Beer");
    keep_named_article("B-07", 0, "Beer");
    CHECK(test, recipes_book_link(book, 601) == NULL);
    CHECK_EQ_STR(test, book->links[0].name, "House cider");
    CHECK_EQ_STR(test, book->links[1].name, "");
}

static void t_a_product_measured_in_ml_has_no_link(ctest_t *test) {
    recipes_book *book = keep_reset();
    keep_article("B-07", SUPPLY_UNIT_PIECE, 24000, 601);
    keep_size(601, SUPPLY_UNIT_ML, 330000);
    CHECK(test, recipes_book_link(book, 601) == NULL);
    keep_size(601, SUPPLY_UNIT_PIECE, 24000);
    CHECK(test, recipes_book_link(book, 601) != NULL);
}

static void t_full_links_count_what_they_could_not_keep(ctest_t *test) {
    recipes_book *book = keep_reset();
    char code[] = "000";
    for (uint32_t index = 0; index <= RECIPES_KEEP_LINKS; index++) {
        code[0] = (char)('0' + index / 100u);
        code[1] = (char)('0' + index / 10u % 10u);
        code[2] = (char)('0' + index % 10u);
        keep_article(code, SUPPLY_UNIT_PIECE, 1000, 1u + index);
    }
    CHECK_EQ_U64(test, book->link_count, 512);
    CHECK_EQ_U64(test, book->links_full, 1);
    keep_article("005", SUPPLY_UNIT_PIECE, 2000, 6);
    CHECK_EQ_U64(test, book->links_full, 1);
    CHECK(test, keep_linked(book) && recipes_book_link(book, 6)->pack_milli == 2000);
}

static void t_the_tables_of_a_night_hold_only_what_it_sold(ctest_t *test) {
    static const recipes_part gin[] = {{201, 50000}};
    static const trade_drain_sold sold[] = {{101, 2000}, {601, 3000}, {101, 1000}, {602, 1000}, {103, 1000}};
    static recipes_tables tables;
    recipes_book *book = keep_reset();
    keep_recipe(101, 1, gin);
    keep_recipe(102, 1, gin);
    keep_recipe(602, 1, gin);
    keep_size(201, SUPPLY_UNIT_ML, 700000);
    keep_article("B-07", SUPPLY_UNIT_PIECE, 24000, 601);
    keep_article("B-08", SUPPLY_UNIT_PIECE, 24000, 602);
    trade_drain_input input = recipes_book_tables(book, sold, 5, &tables);
    CHECK_EQ_U64(test, input.recipe_count, 3);
    CHECK_EQ_U64(test, input.size_count, 2);
    CHECK_EQ_U64(test, tables.own_count, 1);
    CHECK_EQ_U64(test, tables.recipes[1].product, 601);
    CHECK(test, tables.recipes[1].count == 1 && tables.recipes[1].parts[0].stock == 601 && tables.recipes[1].parts[0].amount_milli == 1000);
    CHECK_EQ_U64(test, tables.recipes[2].parts[0].stock, 201);
    CHECK(test, tables.sizes[1].stock == 601 && tables.sizes[1].unit == SUPPLY_UNIT_PIECE && tables.sizes[1].size_milli == 24000);
}

static void own_articles(void) {
    keep_article("W-75", SUPPLY_UNIT_ML, 750000, 1000000001);
    keep_article("B-07", SUPPLY_UNIT_PIECE, 24000, 601);
    keep_article("G-01", SUPPLY_UNIT_ML, 700000, 999999999);
}

static bool pack_is(trade_drain_size pack, uint8_t unit, int32_t size_milli) {
    return pack.unit == unit && pack.size_milli == size_milli;
}

static void t_an_item_of_its_own_takes_its_size_from_its_article(ctest_t *test) {
    recipes_book *book = keep_reset();
    own_articles();
    CHECK_EQ_U64(test, book->link_count, 2);
    CHECK(test, pack_is(recipes_book_pack(book, 1000000001), SUPPLY_UNIT_ML, 750000));
    CHECK(test, pack_is(recipes_book_pack(book, 601), SUPPLY_UNIT_PIECE, 24000));
    CHECK(test, pack_is(recipes_book_pack(book, 999999999), 0, 0));
    keep_size(601, SUPPLY_UNIT_PIECE, 12000);
    CHECK(test, pack_is(recipes_book_pack(book, 601), SUPPLY_UNIT_PIECE, 12000));
}

static void t_the_parts_of_a_night_take_their_articles_size(ctest_t *test) {
    static const recipes_part spritz[] = {{1000000001, 90000}, {601, 400}};
    static const trade_drain_sold sold[] = {{101, 2000}, {601, 3000}};
    static recipes_tables tables;
    recipes_book *book = keep_reset();
    own_articles();
    keep_recipe(101, 2, spritz);
    trade_drain_input input = recipes_book_tables(book, sold, 2, &tables);
    CHECK(test, input.recipe_count == 2 && input.size_count == 2 && tables.own_count == 1);
    CHECK(test, tables.sizes[0].stock == 1000000001 && pack_is(tables.sizes[0], SUPPLY_UNIT_ML, 750000));
    CHECK(test, tables.sizes[1].stock == 601 && pack_is(tables.sizes[1], SUPPLY_UNIT_PIECE, 24000));
}

CTEST_SUITE("recipes_keep",
            {"the_book_is_pinned_by_value", t_the_book_is_pinned_by_value},
            {"the_menu_copy_keeps_items_sorted_with_names_and_groups", t_the_menu_copy_keeps_items_sorted_with_names_and_groups},
            {"a_full_name_is_cut_and_ended", t_a_full_name_is_cut_and_ended},
            {"a_full_name_ends_on_a_whole_letter", t_a_full_name_ends_on_a_whole_letter},
            {"stock_items_are_in_a_stock_category", t_stock_items_are_in_a_stock_category},
            {"recipes_are_set_replaced_and_dropped_in_product_order", t_recipes_are_set_replaced_and_dropped_in_product_order},
            {"a_bad_recipe_is_counted_and_not_kept", t_a_bad_recipe_is_counted_and_not_kept},
            {"a_full_book_counts_what_it_could_not_keep", t_a_full_book_counts_what_it_could_not_keep},
            {"sizes_are_kept_by_stock_and_checked", t_sizes_are_kept_by_stock_and_checked},
            {"counts_beyond_the_tables_are_read_as_full", t_counts_beyond_the_tables_are_read_as_full},
            {"a_piece_article_links_its_product", t_a_piece_article_links_its_product},
            {"a_product_measured_in_ml_has_no_link", t_a_product_measured_in_ml_has_no_link},
            {"a_link_keeps_the_newest_name_of_its_article", t_a_link_keeps_the_newest_name_of_its_article},
            {"full_links_count_what_they_could_not_keep", t_full_links_count_what_they_could_not_keep},
            {"the_tables_of_a_night_hold_only_what_it_sold", t_the_tables_of_a_night_hold_only_what_it_sold},
            {"an_item_of_its_own_takes_its_size_from_its_article", t_an_item_of_its_own_takes_its_size_from_its_article},
            {"the_parts_of_a_night_take_their_articles_size", t_the_parts_of_a_night_take_their_articles_size})
