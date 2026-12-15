#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/recipes/recipes_keep/tests/recipes_keep_kit.h"

static const uint32_t gin_group[] = {7};
static const uint32_t two_groups[] = {3, 7};

static void t_the_book_is_pinned_by_value(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(recipes_book), 84768);
    CHECK_EQ_U64(test, RECIPES_KEEP_RECIPES, 512);
    CHECK_EQ_U64(test, RECIPES_KEEP_SIZES, 256);
    CHECK_EQ_U64(test, RECIPES_KEEP_ITEMS, 512);
    CHECK_EQ_U64(test, RECIPES_KEEP_CATEGORIES, 64);
    CHECK_EQ_STR(test, recipes_keep_module.name, "recipes.keep");
    CHECK_EQ_STR(test, recipes_keep_module.selectors[0].name, "recipes.book");
    CHECK_EQ_U64(test, recipes_keep_module.selectors[0].fold_count, 6);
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
            {"counts_beyond_the_tables_are_read_as_full", t_counts_beyond_the_tables_are_read_as_full})
