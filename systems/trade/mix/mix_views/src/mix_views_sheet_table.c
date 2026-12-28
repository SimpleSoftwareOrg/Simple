#include "systems/trade/mix/mix_views/src/mix_views_sheet_part.h"

static const rows_field mix_views_bar_columns[] = {
    {.name = "id", .shape = MIX_VIEWS_SHEET_NIGHT, .key = MIX_VIEWS_SHEET_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Night"},
    {.name = "name", .shape = MIX_VIEWS_SHEET_GROUP, .key = MIX_VIEWS_SHEET_KEY_NAME, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Group"},
    {.name = "amount", .shape = MIX_VIEWS_SHEET_GROUP, .key = MIX_VIEWS_SHEET_KEY_AMOUNT, .kind = ROWS_COLUMN_MONEY,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Amount"},
    {.name = "name", .shape = MIX_VIEWS_SHEET_PRODUCT, .key = MIX_VIEWS_SHEET_KEY_NAME, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Product"},
    {.name = "count_words", .shape = MIX_VIEWS_SHEET_PRODUCT, .key = MIX_VIEWS_SHEET_KEY_COUNT_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Count"},
    {.name = "amount", .shape = MIX_VIEWS_SHEET_PRODUCT, .key = MIX_VIEWS_SHEET_KEY_AMOUNT, .kind = ROWS_COLUMN_MONEY,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Amount"},
    {.name = "name", .shape = MIX_VIEWS_SHEET_GAP, .key = MIX_VIEWS_SHEET_KEY_NAME, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Difference"},
    {.name = "amount", .shape = MIX_VIEWS_SHEET_GAP, .key = MIX_VIEWS_SHEET_KEY_AMOUNT, .kind = ROWS_COLUMN_MONEY,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Amount"},
    {.name = "text", .shape = MIX_VIEWS_SHEET_NOTE, .key = MIX_VIEWS_SHEET_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Note"},
};

static const rows_list mix_views_bar_lists[] = {
    {.name = "groups", .shape = MIX_VIEWS_SHEET_GROUP, .parent = MIX_VIEWS_SHEET_NIGHT},
    {.name = "products", .shape = MIX_VIEWS_SHEET_PRODUCT, .parent = MIX_VIEWS_SHEET_NIGHT},
    {.name = "gaps", .shape = MIX_VIEWS_SHEET_GAP, .parent = MIX_VIEWS_SHEET_NIGHT},
    {.name = "notes", .shape = MIX_VIEWS_SHEET_NOTE, .parent = MIX_VIEWS_SHEET_NIGHT},
};

const rows_table mix_views_bar_table = {
    .columns = mix_views_bar_columns,
    .lists = mix_views_bar_lists,
    .shape = MIX_VIEWS_SHEET_NIGHT,
    .column_count = sizeof mix_views_bar_columns / sizeof mix_views_bar_columns[0],
    .list_count = sizeof mix_views_bar_lists / sizeof mix_views_bar_lists[0],
};
