#include "lib/base/core/str.h"
#include "systems/trade/recipes/recipes_keep/src/recipes_keep_part.h"

static const char recipes_stock_prefix[] = "Stock: ";

const trade_drain_recipe *recipes_book_recipe(const recipes_book *book, uint32_t product) {
    uint32_t count = recipes_keep_bounded(book->recipe_count, RECIPES_KEEP_RECIPES);
    uint32_t place = recipes_keep_find(book->recipes, count, sizeof book->recipes[0], product);
    return place == RECIPES_KEEP_NONE || product == 0 ? NULL : &book->recipes[place];
}

const trade_drain_size *recipes_book_size(const recipes_book *book, uint32_t stock) {
    uint32_t count = recipes_keep_bounded(book->size_count, RECIPES_KEEP_SIZES);
    uint32_t place = recipes_keep_find(book->sizes, count, sizeof book->sizes[0], stock);
    return place == RECIPES_KEEP_NONE || stock == 0 ? NULL : &book->sizes[place];
}

const recipes_item *recipes_book_item(const recipes_book *book, uint32_t pos_id) {
    uint32_t count = recipes_keep_bounded(book->item_count, RECIPES_KEEP_ITEMS);
    uint32_t place = recipes_keep_find(book->items, count, sizeof book->items[0], pos_id);
    return place == RECIPES_KEEP_NONE || pos_id == 0 ? NULL : &book->items[place];
}

const recipes_category *recipes_book_category(const recipes_book *book, uint32_t group) {
    uint32_t count = recipes_keep_bounded(book->category_count, RECIPES_KEEP_CATEGORIES);
    uint32_t place = recipes_keep_find(book->categories, count, sizeof book->categories[0], group);
    return place == RECIPES_KEEP_NONE || group == 0 ? NULL : &book->categories[place];
}

bool recipes_book_is_stock(const recipes_book *book, const recipes_item *item) {
    uint32_t groups = item->group_count < RECIPES_KEEP_GROUPS ? item->group_count : RECIPES_KEEP_GROUPS;
    for (uint32_t index = 0; index < groups; index++) {
        const recipes_category *category = recipes_book_category(book, item->groups[index]);
        if (category == NULL) continue;
        core_str_t name = core_str_from_bounded(category->name, sizeof category->name);
        if (core_str_starts_with(name, core_str_from_cstr(recipes_stock_prefix))) return true;
    }
    return false;
}

uint32_t recipes_book_users(const recipes_book *book, uint32_t stock) {
    uint32_t count = recipes_keep_bounded(book->recipe_count, RECIPES_KEEP_RECIPES);
    uint32_t users = 0;
    for (uint32_t index = 0; index < count; index++) {
        const trade_drain_recipe *recipe = &book->recipes[index];
        uint32_t parts = recipe->count < RECIPES_PARTS_MAX ? recipe->count : RECIPES_PARTS_MAX;
        for (uint32_t part = 0; part < parts; part++) {
            if (recipe->parts[part].stock == stock) users++;
        }
    }
    return users;
}
