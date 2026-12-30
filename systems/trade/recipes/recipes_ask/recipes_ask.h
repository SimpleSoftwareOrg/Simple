#ifndef SYSTEMS_TRADE_RECIPES_RECIPES_ASK_RECIPES_ASK_H
#define SYSTEMS_TRADE_RECIPES_RECIPES_ASK_RECIPES_ASK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/rows/rows.h"
#include "systems/trade/recipes/catalog/recipes_catalog.h"
#include "systems/trade/recipes/recipes_keep/recipes_keep.h"
#include "systems/trade/recipes/trade_drain/trade_drain.h"

enum { RECIPES_ASK_ARENA_BYTES = 229376, RECIPES_ASK_TEXT_BYTES = 4096 };

enum { RECIPES_ASK_PAGE_BYTES = 24576, RECIPES_ASK_AMOUNT_MAX = 10000, RECIPES_ASK_SIZE_MAX = 100000, RECIPES_ASK_NIGHTS_MAX = 400 };

enum {
    RECIPES_ASK_SHAPE_LINE = 1,
    RECIPES_ASK_SHAPE_PRODUCT = 2,
    RECIPES_ASK_SHAPE_PART = 3,
    RECIPES_ASK_SHAPE_MISSING = 4,
    RECIPES_ASK_SHAPE_DRAINED = 5,
    RECIPES_ASK_SHAPE_PAGE = 6,
    RECIPES_ASK_SHAPE_PAGE_PART = 8,
    RECIPES_ASK_SHAPE_PAGE_PLAIN = 9,
    RECIPES_ASK_KEY_TEXT = 1,
    RECIPES_ASK_KEY_NUMBER = 2
};

enum {
    RECIPES_ASK_PRODUCT_KEY_ID = 1,
    RECIPES_ASK_PRODUCT_KEY_NAME = 2,
    RECIPES_ASK_PRODUCT_KEY_GROUP = 3,
    RECIPES_ASK_PRODUCT_KEY_STATE = 4,
    RECIPES_ASK_PRODUCT_KEY_SIZE = 5,
    RECIPES_ASK_PRODUCT_KEY_USED_BY = 6,
    RECIPES_ASK_PRODUCT_KEY_SUMMARY = 7,
    RECIPES_ASK_PRODUCT_KEY_STATE_WORDS = 8
};

enum {
    RECIPES_ASK_PART_KEY_ID = 1,
    RECIPES_ASK_PART_KEY_OPEN = 2,
    RECIPES_ASK_PART_KEY_AMOUNT = 3,
    RECIPES_ASK_PART_KEY_NAME = 4,
    RECIPES_ASK_PART_KEY_PACK = 5,
    RECIPES_ASK_PART_KEY_AMOUNT_NUMBER = 6,
    RECIPES_ASK_PART_KEY_UNIT = 7
};

enum {
    RECIPES_ASK_FACT_ON_MENU = 20,
    RECIPES_ASK_FACT_STOCK = 21,
    RECIPES_ASK_FACT_RECIPE = 22,
    RECIPES_ASK_FACT_SIZE = 23,
    RECIPES_ASK_FACT_UNIT = 24,
    RECIPES_ASK_FACT_USED_BY = 25,
    RECIPES_ASK_FACT_MORE_USERS = 26,
    RECIPES_ASK_FACT_ROLE = 27,
    RECIPES_ASK_FACT_ARTICLE_CODE = 28,
    RECIPES_ASK_FACT_PRODUCT_NUMBER = 29
};

enum { RECIPES_ASK_SUMMARY_MAX = 200 };

typedef struct recipes_ask_scratch {
    _Alignas(16) unsigned char arena[RECIPES_ASK_ARENA_BYTES];
    char text[RECIPES_ASK_TEXT_BYTES];
    trade_drain_output night;
    trade_drain_output total;
    recipes_tables tables;
} recipes_ask_scratch;

_Static_assert(sizeof(recipes_ask_scratch) == 283680, "the ask scratch is 283,680 bytes");
_Static_assert(RECIPES_ASK_AMOUNT_MAX * 1000 == RECIPES_AMOUNT_MILLI_MAX, "the amount limit is the catalog's");
_Static_assert(RECIPES_ASK_SIZE_MAX * 1000 == RECIPES_SIZE_MILLI_MAX, "the size limit is the catalog's");

typedef struct recipes_ask_place {
    unsigned char *place;
    uint32_t capacity;
    uint32_t bytes;
} recipes_ask_place;

extern const ev_module recipes_ask_module;
extern const rows_table recipes_ask_product_table;
extern const rows_table recipes_ask_page_table;

__attribute__((warn_unused_result)) bool recipes_ask_product_collect(const recipes_book *book, uint32_t product, recipes_ask_place *place);

#endif
