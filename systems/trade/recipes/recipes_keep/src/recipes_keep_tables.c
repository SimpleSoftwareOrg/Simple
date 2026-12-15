#include <string.h>

#include "systems/trade/recipes/recipes_keep/src/recipes_keep_part.h"

static bool taken(const recipes_tables *tables, uint32_t product) {
    for (uint32_t index = 0; index < tables->recipe_count; index++) {
        if (tables->recipes[index].product == product) return true;
    }
    return false;
}

static void add_size(const recipes_book *book, uint32_t stock, recipes_tables *tables) {
    trade_drain_size pack = recipes_book_pack(book, stock);
    for (uint32_t index = 0; index < tables->size_count; index++) {
        if (tables->sizes[index].stock == stock) return;
    }
    if (pack.size_milli <= 0 || tables->size_count >= RECIPES_KEEP_SIZES) return;
    tables->sizes[tables->size_count] = pack;
    tables->size_count++;
}

static void add_own(const recipes_book *book, const recipes_link *link, recipes_tables *tables) {
    tables->recipes[tables->recipe_count] =
        (trade_drain_recipe){.product = link->stock, .count = 1, .parts = {{.stock = link->stock, .amount_milli = TRADE_DRAIN_MILLI}}};
    tables->recipe_count++;
    tables->own_count++;
    add_size(book, link->stock, tables);
}

static void take_product(const recipes_book *book, uint32_t product, recipes_tables *tables) {
    const trade_drain_recipe *recipe = recipes_book_recipe(book, product);
    const recipes_link *link = recipe == NULL ? recipes_book_link(book, product) : NULL;
    if (taken(tables, product)) return;
    if (link != NULL) add_own(book, link, tables);
    if (recipe == NULL) return;
    tables->recipes[tables->recipe_count] = *recipe;
    tables->recipe_count++;
    for (uint32_t part = 0; part < recipe->count && part < TRADE_DRAIN_PARTS_MAX; part++) add_size(book, recipe->parts[part].stock, tables);
}

trade_drain_input recipes_book_tables(const recipes_book *book, const trade_drain_sold *sold, uint32_t sold_count, recipes_tables *tables) {
    uint32_t count = recipes_keep_bounded(sold_count, TRADE_DRAIN_SOLD_MAX);
    memset(tables, 0, sizeof *tables);
    tables->size_count = recipes_keep_bounded(book->size_count, RECIPES_KEEP_SIZES);
    memcpy(tables->sizes, book->sizes, tables->size_count * sizeof tables->sizes[0]);
    for (uint32_t index = 0; index < count; index++) take_product(book, sold[index].product, tables);
    return (trade_drain_input){.recipes = tables->recipes, .recipe_count = tables->recipe_count, .sizes = tables->sizes,
                               .size_count = tables->size_count, .sold = sold, .sold_count = count};
}
