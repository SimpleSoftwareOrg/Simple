#include "systems/money/pos/view_products/view_products.h"

static const rows_field view_products_list_columns[] = {
    {.name = "id", .shape = VIEW_PRODUCTS_SHAPE_PRODUCT, .key = VIEW_PRODUCTS_DATA_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "open", .shape = VIEW_PRODUCTS_SHAPE_PRODUCT, .key = VIEW_PRODUCTS_DATA_KEY_OPEN,
     .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open"},
    {.name = "name", .shape = VIEW_PRODUCTS_SHAPE_PRODUCT, .key = VIEW_PRODUCTS_DATA_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Name"},
    {.name = "price", .shape = VIEW_PRODUCTS_SHAPE_PRODUCT, .key = VIEW_PRODUCTS_DATA_KEY_PRICE,
     .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Price"},
    {.name = "groups", .shape = VIEW_PRODUCTS_SHAPE_PRODUCT, .key = VIEW_PRODUCTS_DATA_KEY_GROUPS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Category"},
    {.name = "group_id", .shape = VIEW_PRODUCTS_SHAPE_PRODUCT, .key = VIEW_PRODUCTS_DATA_KEY_GROUP_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Category number"},
    {.name = "sale", .shape = VIEW_PRODUCTS_SHAPE_PRODUCT, .key = VIEW_PRODUCTS_DATA_KEY_SALE,
     .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "On sale"},
    {.name = "sale_words", .shape = VIEW_PRODUCTS_SHAPE_PRODUCT, .key = VIEW_PRODUCTS_DATA_KEY_SALE_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "On sale",
     .words_of = VIEW_PRODUCTS_DATA_KEY_SALE},
    {.name = "sync", .shape = VIEW_PRODUCTS_SHAPE_PRODUCT, .key = VIEW_PRODUCTS_DATA_KEY_SYNC,
     .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Till"},
    {.name = "sync_words", .shape = VIEW_PRODUCTS_SHAPE_PRODUCT, .key = VIEW_PRODUCTS_DATA_KEY_SYNC_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Till",
     .words_of = VIEW_PRODUCTS_DATA_KEY_SYNC},
    {.name = "why", .shape = VIEW_PRODUCTS_SHAPE_PRODUCT, .key = VIEW_PRODUCTS_DATA_KEY_WHY,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "What the till said"},
};

const rows_table view_products_list_table = {
    .columns = view_products_list_columns,
    .shape = VIEW_PRODUCTS_SHAPE_PRODUCT,
    .column_count = sizeof view_products_list_columns / sizeof view_products_list_columns[0],
};

static const rows_field view_products_changes_columns[] = {
    {.name = "id", .shape = VIEW_PRODUCTS_SHAPE_CHANGE, .key = VIEW_PRODUCTS_CHANGE_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "open", .shape = VIEW_PRODUCTS_SHAPE_CHANGE, .key = VIEW_PRODUCTS_CHANGE_KEY_OPEN,
     .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open", .thing = "product"},
    {.name = "name", .shape = VIEW_PRODUCTS_SHAPE_CHANGE, .key = VIEW_PRODUCTS_CHANGE_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Name"},
    {.name = "kind", .shape = VIEW_PRODUCTS_SHAPE_CHANGE, .key = VIEW_PRODUCTS_CHANGE_KEY_KIND,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "What"},
    {.name = "asked", .shape = VIEW_PRODUCTS_SHAPE_CHANGE, .key = VIEW_PRODUCTS_CHANGE_KEY_ASKED,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Asked for"},
    {.name = "sync", .shape = VIEW_PRODUCTS_SHAPE_CHANGE, .key = VIEW_PRODUCTS_CHANGE_KEY_SYNC,
     .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Till"},
    {.name = "sync_words", .shape = VIEW_PRODUCTS_SHAPE_CHANGE, .key = VIEW_PRODUCTS_CHANGE_KEY_SYNC_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Till",
     .words_of = VIEW_PRODUCTS_CHANGE_KEY_SYNC},
    {.name = "why", .shape = VIEW_PRODUCTS_SHAPE_CHANGE, .key = VIEW_PRODUCTS_CHANGE_KEY_WHY,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "What the till said"},
};

const rows_table view_products_changes_table = {
    .columns = view_products_changes_columns,
    .shape = VIEW_PRODUCTS_SHAPE_CHANGE,
    .column_count = sizeof view_products_changes_columns / sizeof view_products_changes_columns[0],
};

static const rows_field view_products_one_columns[] = {
    {.name = "id", .shape = VIEW_PRODUCTS_SHAPE_ONE, .key = VIEW_PRODUCTS_DATA_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "open", .shape = VIEW_PRODUCTS_SHAPE_ONE, .key = VIEW_PRODUCTS_DATA_KEY_OPEN,
     .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open"},
    {.name = "name", .shape = VIEW_PRODUCTS_SHAPE_ONE, .key = VIEW_PRODUCTS_DATA_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Name"},
    {.name = "price", .shape = VIEW_PRODUCTS_SHAPE_ONE, .key = VIEW_PRODUCTS_DATA_KEY_PRICE,
     .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Price"},
    {.name = "groups", .shape = VIEW_PRODUCTS_SHAPE_ONE, .key = VIEW_PRODUCTS_DATA_KEY_GROUPS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Category"},
    {.name = "group_id", .shape = VIEW_PRODUCTS_SHAPE_ONE, .key = VIEW_PRODUCTS_DATA_KEY_GROUP_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Category number"},
    {.name = "sale", .shape = VIEW_PRODUCTS_SHAPE_ONE, .key = VIEW_PRODUCTS_DATA_KEY_SALE,
     .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "On sale"},
    {.name = "sale_words", .shape = VIEW_PRODUCTS_SHAPE_ONE, .key = VIEW_PRODUCTS_DATA_KEY_SALE_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "On sale",
     .words_of = VIEW_PRODUCTS_DATA_KEY_SALE},
    {.name = "sync", .shape = VIEW_PRODUCTS_SHAPE_ONE, .key = VIEW_PRODUCTS_DATA_KEY_SYNC,
     .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Till"},
    {.name = "sync_words", .shape = VIEW_PRODUCTS_SHAPE_ONE, .key = VIEW_PRODUCTS_DATA_KEY_SYNC_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Till",
     .words_of = VIEW_PRODUCTS_DATA_KEY_SYNC},
    {.name = "why", .shape = VIEW_PRODUCTS_SHAPE_ONE, .key = VIEW_PRODUCTS_DATA_KEY_WHY,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "What the till said"},
    {.name = "asked", .shape = VIEW_PRODUCTS_SHAPE_ONE, .key = VIEW_PRODUCTS_DATA_KEY_ASKED,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Asked for"},
};

const rows_table view_products_one_table = {
    .columns = view_products_one_columns,
    .shape = VIEW_PRODUCTS_SHAPE_ONE,
    .column_count = sizeof view_products_one_columns / sizeof view_products_one_columns[0],
};
