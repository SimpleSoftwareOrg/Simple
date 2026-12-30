#ifndef SYSTEMS_MONEY_POS_VIEW_CATEGORIES_VIEW_CATEGORIES_H
#define SYSTEMS_MONEY_POS_VIEW_CATEGORIES_VIEW_CATEGORIES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/rows/rows.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/items/items.h"

enum {
    VIEW_CATEGORIES_SHAPE_HEAD = 1,
    VIEW_CATEGORIES_SHAPE_LINE = 2,
    VIEW_CATEGORIES_SHAPE_TEXT = 3,
    VIEW_CATEGORIES_SHAPE_CATEGORY = 4,
    VIEW_CATEGORIES_SHAPE_PAGE = 5,
    VIEW_CATEGORIES_SHAPE_WAITING = 7
};

enum {
    VIEW_CATEGORIES_KEY_TEXT = 1,
    VIEW_CATEGORIES_KEY_NUMBER = 2,
    VIEW_CATEGORIES_KEY_ID = 3,
    VIEW_CATEGORIES_KEY_PRICE = 4,
    VIEW_CATEGORIES_KEY_NAME = 5,
    VIEW_CATEGORIES_KEY_REASON = 6,
    VIEW_CATEGORIES_KEY_GROUP = 7,
    VIEW_CATEGORIES_KEY_ORDER = 8,
    VIEW_CATEGORIES_KEY_STAND = 9
};

enum {
    VIEW_CATEGORIES_CATEGORY_KEY_ID = 1,
    VIEW_CATEGORIES_CATEGORY_KEY_OPEN = 2,
    VIEW_CATEGORIES_CATEGORY_KEY_NAME = 3,
    VIEW_CATEGORIES_CATEGORY_KEY_ON_SALE = 4,
    VIEW_CATEGORIES_CATEGORY_KEY_RETIRED = 5,
    VIEW_CATEGORIES_CATEGORY_KEY_ORDER = 6,
    VIEW_CATEGORIES_CATEGORY_KEY_SYNC = 7,
    VIEW_CATEGORIES_CATEGORY_KEY_WHY = 8,
    VIEW_CATEGORIES_CATEGORY_KEY_SYNC_WORDS = 9
};

enum {
    VIEW_CATEGORIES_FACT_TO_GROUP = 20,
    VIEW_CATEGORIES_FACT_NAME = 21,
    VIEW_CATEGORIES_FACT_ON_SALE_COUNT = 22,
    VIEW_CATEGORIES_FACT_WAITS = 23,
    VIEW_CATEGORIES_FACT_KIND = 24,
    VIEW_CATEGORIES_FACT_STATE = 25,
    VIEW_CATEGORIES_FACT_TILL_WORDS = 26,
    VIEW_CATEGORIES_FACT_NEW_NAME = 27,
    VIEW_CATEGORIES_FACT_OLD_NAME = 28,
    VIEW_CATEGORIES_FACT_IN_TILL = 29,
    VIEW_CATEGORIES_FACT_NEW_PLACE_NUMBER = 30,
    VIEW_CATEGORIES_FACT_TILL_WORDS_CUT = 31,
    VIEW_CATEGORIES_FACT_SERVER_WORDS = 32
};

enum { VIEW_CATEGORIES_TEXT_BUDGET = 24000, VIEW_CATEGORIES_CLOSING_RESERVE = 128 };

typedef struct view_categories_scratch {
    uint32_t keys[POS_ITEMS_CAP];
} view_categories_scratch;

_Static_assert(sizeof(view_categories_scratch) == 2048, "the view scratch is 2,048 bytes");

typedef struct view_categories_read {
    const items_menu *menu;
    view_categories_scratch *scratch;
    uint32_t before;
    uint32_t group;
    uint8_t rows;
    bool owner;
    bool sold_only;
    uint8_t reserved[5];
} view_categories_read;

__attribute__((warn_unused_result)) bool view_categories_list_collect(const view_categories_read *read, unsigned char *place, uint32_t capacity,
                                                                      uint32_t *bytes);
__attribute__((warn_unused_result)) bool view_categories_list_before(const view_categories_read *read, core_str_t after, uint32_t *before);

__attribute__((warn_unused_result)) bool view_categories_waiting_collect(const view_categories_read *read, unsigned char *place, uint32_t capacity,
                                                                         uint32_t *bytes);
__attribute__((warn_unused_result)) bool view_categories_waiting_before(const view_categories_read *read, core_str_t after, uint32_t *before);

extern const ev_module view_categories_module;
extern const rows_table view_categories_list_table;
extern const rows_table view_categories_page_table;
extern const rows_table view_categories_waiting_table;

#endif
