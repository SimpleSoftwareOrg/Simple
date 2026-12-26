#include <stddef.h>

#include "systems/trade/recipes/recipes_ask/recipes_ask.h"

static const rows_field recipes_ask_product_columns[] = {
    {.name = "id", .shape = RECIPES_ASK_SHAPE_PRODUCT, .key = RECIPES_ASK_PRODUCT_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "name", .shape = RECIPES_ASK_SHAPE_PRODUCT, .key = RECIPES_ASK_PRODUCT_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Name"},
    {.name = "group", .shape = RECIPES_ASK_SHAPE_PRODUCT, .key = RECIPES_ASK_PRODUCT_KEY_GROUP,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Category"},
    {.name = "state", .shape = RECIPES_ASK_SHAPE_PRODUCT, .key = RECIPES_ASK_PRODUCT_KEY_STATE,
     .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Recipe"},
    {.name = "state_words", .shape = RECIPES_ASK_SHAPE_PRODUCT, .key = RECIPES_ASK_PRODUCT_KEY_STATE_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Recipe",
     .words_of = RECIPES_ASK_PRODUCT_KEY_STATE},
    {.name = "size", .shape = RECIPES_ASK_SHAPE_PRODUCT, .key = RECIPES_ASK_PRODUCT_KEY_SIZE,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Size"},
    {.name = "used_by", .shape = RECIPES_ASK_SHAPE_PRODUCT, .key = RECIPES_ASK_PRODUCT_KEY_USED_BY,
     .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Used by"},
    {.name = "summary", .shape = RECIPES_ASK_SHAPE_PRODUCT, .key = RECIPES_ASK_PRODUCT_KEY_SUMMARY,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Recipe"},
    {.name = "id", .shape = RECIPES_ASK_SHAPE_PART, .key = RECIPES_ASK_PART_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "open", .shape = RECIPES_ASK_SHAPE_PART, .key = RECIPES_ASK_PART_KEY_OPEN,
     .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open"},
    {.name = "amount", .shape = RECIPES_ASK_SHAPE_PART, .key = RECIPES_ASK_PART_KEY_AMOUNT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "How much"},
    {.name = "name", .shape = RECIPES_ASK_SHAPE_PART, .key = RECIPES_ASK_PART_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "What"},
    {.name = "pack", .shape = RECIPES_ASK_SHAPE_PART, .key = RECIPES_ASK_PART_KEY_PACK,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Bottle or pack"},
    {.name = "amount_number", .shape = RECIPES_ASK_SHAPE_PART, .key = RECIPES_ASK_PART_KEY_AMOUNT_NUMBER,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Amount"},
    {.name = "unit", .shape = RECIPES_ASK_SHAPE_PART, .key = RECIPES_ASK_PART_KEY_UNIT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Unit"},
};

static const rows_list recipes_ask_product_lists[] = {
    {.name = "parts", .shape = RECIPES_ASK_SHAPE_PART, .parent = RECIPES_ASK_SHAPE_PRODUCT},
};

const rows_table recipes_ask_product_table = {
    .columns = recipes_ask_product_columns,
    .lists = recipes_ask_product_lists,
    .shape = RECIPES_ASK_SHAPE_PRODUCT,
    .column_count = sizeof recipes_ask_product_columns / sizeof recipes_ask_product_columns[0],
    .list_count = sizeof recipes_ask_product_lists / sizeof recipes_ask_product_lists[0],
};
