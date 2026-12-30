#ifndef SYSTEMS_MONEY_POS_VIEW_PRODUCTS_VIEW_PRODUCTS_H
#define SYSTEMS_MONEY_POS_VIEW_PRODUCTS_VIEW_PRODUCTS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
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
    VIEW_PRODUCTS_SHAPE_ONE = 6,
    VIEW_PRODUCTS_SHAPE_PAGE = 7,
    VIEW_PRODUCTS_SHAPE_WAITING = 10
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

enum {
    VIEW_PRODUCTS_PAGE_KEY_ID = VIEW_PRODUCTS_DATA_KEY_ID,
    VIEW_PRODUCTS_PAGE_KEY_OPEN = VIEW_PRODUCTS_DATA_KEY_OPEN,
    VIEW_PRODUCTS_PAGE_KEY_NAME = VIEW_PRODUCTS_DATA_KEY_NAME,
    VIEW_PRODUCTS_PAGE_KEY_PRICE = VIEW_PRODUCTS_DATA_KEY_PRICE
};

enum {
    VIEW_PRODUCTS_FACT_SALE = 20,
    VIEW_PRODUCTS_FACT_WAITS = 21,
    VIEW_PRODUCTS_FACT_NEW_PRICE = 22,
    VIEW_PRODUCTS_FACT_KIND = 23,
    VIEW_PRODUCTS_FACT_STATE = 24,
    VIEW_PRODUCTS_FACT_TILL_WORDS = 25,
    VIEW_PRODUCTS_FACT_IN_TILL = 26,
    VIEW_PRODUCTS_FACT_NEW_NAME = 27,
    VIEW_PRODUCTS_FACT_OLD_NAME = 28,
    VIEW_PRODUCTS_FACT_GROUP_ASKED = 29,
    VIEW_PRODUCTS_FACT_NEW_GROUP = 30,
    VIEW_PRODUCTS_FACT_NEW_GROUP_NUMBER = 31,
    VIEW_PRODUCTS_FACT_OLD_GROUP = 32,
    VIEW_PRODUCTS_FACT_OLD_GROUP_NUMBER = 33,
    VIEW_PRODUCTS_FACT_OLD_GROUPS_COUNT = 34,
    VIEW_PRODUCTS_FACT_OLD_PRICE = 35,
    VIEW_PRODUCTS_FACT_NEW_SALE = 36,
    VIEW_PRODUCTS_FACT_TILL_WORDS_CUT = 37,
    VIEW_PRODUCTS_FACT_SERVER_WORDS = 38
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
extern const rows_table view_products_page_table;
extern const rows_table view_products_waiting_table;

typedef struct view_products_read {
    const items_menu *menu;
    view_products_scratch *scratch;
    uint32_t group;
    uint32_t product;
    uint32_t before;
    uint8_t rows;
    bool owner;
    uint8_t reserved[2];
} view_products_read;

__attribute__((warn_unused_result)) bool view_products_list_collect(const view_products_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes);
__attribute__((warn_unused_result)) bool view_products_list_before(const view_products_read *read, core_str_t after, uint32_t *before);
__attribute__((warn_unused_result)) bool view_products_changes_collect(const view_products_read *read, unsigned char *place, uint32_t capacity,
                                                                       uint32_t *bytes);
__attribute__((warn_unused_result)) bool view_products_changes_before(const view_products_read *read, core_str_t after, uint32_t *before);
__attribute__((warn_unused_result)) bool view_products_one_collect(const view_products_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes);
__attribute__((warn_unused_result)) bool view_products_group_from_text(core_str_t text, uint32_t *group);
__attribute__((warn_unused_result)) bool view_products_product_from_text(const items_menu *menu, core_str_t text, uint32_t *product);

__attribute__((warn_unused_result)) size_t view_products_asked_words(const items_menu *menu, const items_change_info *change, core_buf_t *buffer);

#endif
