#ifndef SYSTEMS_MONEY_POS_VIEW_PRODUCTS_VIEW_PRODUCTS_H
#define SYSTEMS_MONEY_POS_VIEW_PRODUCTS_VIEW_PRODUCTS_H

#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/rows/rows.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/items/items.h"

enum {
    VIEW_PRODUCTS_SHAPE_HEAD = 1,
    VIEW_PRODUCTS_SHAPE_LINE = 2,
    VIEW_PRODUCTS_SHAPE_TEXT = 3,
    VIEW_PRODUCTS_SHAPE_PRODUCT = 4,
    VIEW_PRODUCTS_SHAPE_CHANGE = 5,
    VIEW_PRODUCTS_SHAPE_ONE = 6
};

enum {
    VIEW_PRODUCTS_KEY_TEXT = 1,
    VIEW_PRODUCTS_KEY_NUMBER = 2,
    VIEW_PRODUCTS_KEY_ID = 3,
    VIEW_PRODUCTS_KEY_PRICE = 4,
    VIEW_PRODUCTS_KEY_NAME = 5,
    VIEW_PRODUCTS_KEY_REASON = 6,
    VIEW_PRODUCTS_KEY_GROUP = 7,
    VIEW_PRODUCTS_KEY_INVENTORY = 8,
    VIEW_PRODUCTS_KEY_OFFSET = 9
};

enum {
    VIEW_PRODUCTS_DATA_KEY_ID = 1,
    VIEW_PRODUCTS_DATA_KEY_OPEN = 2,
    VIEW_PRODUCTS_DATA_KEY_NAME = 3,
    VIEW_PRODUCTS_DATA_KEY_PRICE = 4,
    VIEW_PRODUCTS_DATA_KEY_GROUPS = 5,
    VIEW_PRODUCTS_DATA_KEY_GROUP_ID = 6,
    VIEW_PRODUCTS_DATA_KEY_SALE = 7,
    VIEW_PRODUCTS_DATA_KEY_SYNC = 8,
    VIEW_PRODUCTS_DATA_KEY_WHY = 9,
    VIEW_PRODUCTS_DATA_KEY_ASKED = 10,
    VIEW_PRODUCTS_DATA_KEY_SALE_WORDS = 11,
    VIEW_PRODUCTS_DATA_KEY_SYNC_WORDS = 12
};

enum {
    VIEW_PRODUCTS_CHANGE_KEY_ID = 1,
    VIEW_PRODUCTS_CHANGE_KEY_OPEN = 2,
    VIEW_PRODUCTS_CHANGE_KEY_NAME = 3,
    VIEW_PRODUCTS_CHANGE_KEY_KIND = 4,
    VIEW_PRODUCTS_CHANGE_KEY_ASKED = 5,
    VIEW_PRODUCTS_CHANGE_KEY_SYNC = 6,
    VIEW_PRODUCTS_CHANGE_KEY_WHY = 7,
    VIEW_PRODUCTS_CHANGE_KEY_SYNC_WORDS = 8
};

enum { VIEW_PRODUCTS_TEXT_BUDGET = 24000, VIEW_PRODUCTS_CLOSING_RESERVE = 128 };

typedef struct view_products_scratch {
    uint32_t keys[POS_ITEMS_CAP];
} view_products_scratch;

_Static_assert(sizeof(view_products_scratch) == 2048, "the view scratch is 2,048 bytes");

extern const ev_module view_products_module;
extern const rows_table view_products_list_table;
extern const rows_table view_products_changes_table;
extern const rows_table view_products_one_table;

size_t view_products_asked_words(const items_menu *menu, const items_change_info *change, core_buf_t *buffer);

#endif
