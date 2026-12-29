#ifndef SYSTEMS_TRADE_RECIPES_RECIPES_KEEP_RECIPES_KEEP_H
#define SYSTEMS_TRADE_RECIPES_RECIPES_KEEP_RECIPES_KEEP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/trade/recipes/catalog/recipes_catalog.h"
#include "systems/trade/recipes/trade_drain/trade_drain.h"
#include "systems/trade/supply/catalog/supply_catalog.h"

enum {
    RECIPES_KEEP_RECIPES = 512,
    RECIPES_KEEP_SIZES = 256,
    RECIPES_KEEP_ITEMS = 512,
    RECIPES_KEEP_CATEGORIES = 64,
    RECIPES_KEEP_GROUPS = 4,
    RECIPES_KEEP_NAME_BYTES = 56,
    RECIPES_KEEP_LINKS = 512,
    RECIPES_KEEP_BIND_ARTICLE = 0,
    RECIPES_KEEP_OWN_STOCK_MIN = 1000000000
};

static const uint32_t RECIPES_KEEP_NONE = UINT32_MAX;

typedef struct recipes_item {
    uint32_t pos_id;
    uint32_t groups[RECIPES_KEEP_GROUPS];
    uint8_t group_count;
    uint8_t status;
    uint8_t reserved[2];
    char name[RECIPES_KEEP_NAME_BYTES];
} recipes_item;

typedef struct recipes_category {
    uint32_t group;
    char name[RECIPES_KEEP_NAME_BYTES];
} recipes_category;

typedef struct recipes_link {
    uint32_t stock;
    int32_t pack_milli;
    char eik[SUPPLY_EIK_BYTES];
    char code[SUPPLY_CODE_BYTES];
    uint8_t unit;
    uint8_t reserved[2];
    char name[SUPPLY_NAME_BYTES];
} recipes_link;

typedef struct recipes_book {
    trade_drain_recipe recipes[RECIPES_KEEP_RECIPES];
    trade_drain_size sizes[RECIPES_KEEP_SIZES];
    recipes_item items[RECIPES_KEEP_ITEMS];
    recipes_category categories[RECIPES_KEEP_CATEGORIES];
    recipes_link links[RECIPES_KEEP_LINKS];
    uint32_t recipe_count;
    uint32_t size_count;
    uint32_t item_count;
    uint32_t category_count;
    uint32_t recipes_full;
    uint32_t sizes_full;
    uint32_t menu_full;
    uint32_t refused;
    uint32_t link_count;
    uint32_t links_full;
} recipes_book;

typedef struct recipes_tables {
    trade_drain_recipe recipes[TRADE_DRAIN_SOLD_MAX];
    trade_drain_size sizes[RECIPES_KEEP_SIZES];
    uint32_t recipe_count;
    uint32_t size_count;
    uint32_t own_count;
} recipes_tables;

typedef struct recipes_keep_state {
    recipes_book book;
} recipes_keep_state;

_Static_assert(sizeof(trade_drain_recipe) == 72, "a recipe is 72 bytes");
_Static_assert(sizeof(trade_drain_size) == 12, "a size is 12 bytes");
_Static_assert(sizeof(recipes_item) == 80, "a menu item is 80 bytes");
_Static_assert(sizeof(recipes_category) == 60, "a category is 60 bytes");
_Static_assert(sizeof(recipes_link) == 96, "a link is 96 bytes");
_Static_assert(sizeof(recipes_book) == 133928, "the book is 133,928 bytes");
_Static_assert(sizeof(recipes_tables) == 21516, "the tables of a night are 21,516 bytes");
_Static_assert(RECIPES_KEEP_RECIPES == TRADE_DRAIN_RECIPES_MAX && RECIPES_KEEP_SIZES == TRADE_DRAIN_SIZES_MAX, "drain limits");
_Static_assert(RECIPES_PARTS_MAX == TRADE_DRAIN_PARTS_MAX, "a recipe holds as many parts as trade_drain takes");

extern const ev_module recipes_keep_module;

__attribute__((warn_unused_result)) const trade_drain_recipe *recipes_book_recipe(const recipes_book *book, uint32_t product);
__attribute__((warn_unused_result)) const trade_drain_size *recipes_book_size(const recipes_book *book, uint32_t stock);
__attribute__((warn_unused_result)) const recipes_item *recipes_book_item(const recipes_book *book, uint32_t pos_id);
__attribute__((warn_unused_result)) const recipes_category *recipes_book_category(const recipes_book *book, uint32_t group);
__attribute__((warn_unused_result)) bool recipes_book_is_stock(const recipes_book *book, const recipes_item *item);
__attribute__((warn_unused_result)) uint32_t recipes_book_users(const recipes_book *book, uint32_t stock);
__attribute__((warn_unused_result)) const recipes_link *recipes_book_link(const recipes_book *book, uint32_t product);
__attribute__((warn_unused_result)) bool recipes_keep_links(const supply_article_set *event);
__attribute__((warn_unused_result)) trade_drain_size recipes_book_pack(const recipes_book *book, uint32_t stock);
__attribute__((warn_unused_result)) trade_drain_input recipes_book_tables(const recipes_book *book, const trade_drain_sold *sold, uint32_t sold_count,
                                                                          recipes_tables *tables);

#endif
