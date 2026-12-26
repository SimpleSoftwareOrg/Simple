#include "systems/money/pos/view_categories/view_categories.h"

static const rows_field view_categories_list_columns[] = {
    {.name = "id", .shape = VIEW_CATEGORIES_SHAPE_CATEGORY, .key = VIEW_CATEGORIES_CATEGORY_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "open", .shape = VIEW_CATEGORIES_SHAPE_CATEGORY, .key = VIEW_CATEGORIES_CATEGORY_KEY_OPEN,
     .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open"},
    {.name = "name", .shape = VIEW_CATEGORIES_SHAPE_CATEGORY, .key = VIEW_CATEGORIES_CATEGORY_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Category"},
    {.name = "on_sale", .shape = VIEW_CATEGORIES_SHAPE_CATEGORY, .key = VIEW_CATEGORIES_CATEGORY_KEY_ON_SALE,
     .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "On sale"},
    {.name = "retired", .shape = VIEW_CATEGORIES_SHAPE_CATEGORY, .key = VIEW_CATEGORIES_CATEGORY_KEY_RETIRED,
     .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Not on sale"},
    {.name = "order", .shape = VIEW_CATEGORIES_SHAPE_CATEGORY, .key = VIEW_CATEGORIES_CATEGORY_KEY_ORDER,
     .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Order"},
    {.name = "sync", .shape = VIEW_CATEGORIES_SHAPE_CATEGORY, .key = VIEW_CATEGORIES_CATEGORY_KEY_SYNC,
     .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Till"},
    {.name = "sync_words", .shape = VIEW_CATEGORIES_SHAPE_CATEGORY, .key = VIEW_CATEGORIES_CATEGORY_KEY_SYNC_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Till",
     .words_of = VIEW_CATEGORIES_CATEGORY_KEY_SYNC},
    {.name = "why", .shape = VIEW_CATEGORIES_SHAPE_CATEGORY, .key = VIEW_CATEGORIES_CATEGORY_KEY_WHY,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "What the till said"},
};

const rows_table view_categories_list_table = {
    .columns = view_categories_list_columns,
    .shape = VIEW_CATEGORIES_SHAPE_CATEGORY,
    .column_count = sizeof view_categories_list_columns / sizeof view_categories_list_columns[0],
};
