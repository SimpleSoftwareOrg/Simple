#include "systems/trade/mix/mix_views/src/mix_views_sheet_part.h"

static const rows_field mix_views_bar_columns[] = {
    {.name = "id", .shape = MIX_VIEWS_SHEET_NIGHT, .key = MIX_VIEWS_SHEET_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Night"},
    {.name = "day_words", .shape = MIX_VIEWS_SHEET_NIGHT, .key = MIX_VIEWS_SHEET_KEY_DAY, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Day"},
    {.name = "name", .shape = MIX_VIEWS_SHEET_LINE, .key = MIX_VIEWS_SHEET_KEY_NAME, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Line"},
    {.name = "count_words", .shape = MIX_VIEWS_SHEET_LINE, .key = MIX_VIEWS_SHEET_KEY_COUNT_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Count"},
    {.name = "amount", .shape = MIX_VIEWS_SHEET_LINE, .key = MIX_VIEWS_SHEET_KEY_AMOUNT, .kind = ROWS_COLUMN_MONEY,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Amount"},
    {.name = "text", .shape = MIX_VIEWS_SHEET_NOTE, .key = MIX_VIEWS_SHEET_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Note"},
    {.name = "name", .shape = MIX_VIEWS_SHEET_TOTAL, .key = MIX_VIEWS_SHEET_KEY_NAME, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Sum"},
    {.name = "amount", .shape = MIX_VIEWS_SHEET_TOTAL, .key = MIX_VIEWS_SHEET_KEY_AMOUNT, .kind = ROWS_COLUMN_MONEY,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Amount"},
    {.name = "name", .shape = MIX_VIEWS_SHEET_BEST, .key = MIX_VIEWS_SHEET_KEY_NAME, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "List"},
    {.name = "name", .shape = MIX_VIEWS_SHEET_SELLER, .key = MIX_VIEWS_SHEET_KEY_NAME, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Product"},
    {.name = "count_words", .shape = MIX_VIEWS_SHEET_SELLER, .key = MIX_VIEWS_SHEET_KEY_COUNT_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Count"},
    {.name = "amount", .shape = MIX_VIEWS_SHEET_SELLER, .key = MIX_VIEWS_SHEET_KEY_AMOUNT, .kind = ROWS_COLUMN_MONEY,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Amount"},
};

static const rows_list mix_views_bar_lists[] = {
    {.name = "words", .shape = MIX_VIEWS_SHEET_NOTE, .parent = MIX_VIEWS_SHEET_NIGHT},
    {.name = "lines", .shape = MIX_VIEWS_SHEET_LINE, .parent = MIX_VIEWS_SHEET_NIGHT},
    {.name = "totals", .shape = MIX_VIEWS_SHEET_TOTAL, .parent = MIX_VIEWS_SHEET_NIGHT},
    {.name = "best", .shape = MIX_VIEWS_SHEET_BEST, .parent = MIX_VIEWS_SHEET_NIGHT},
    {.name = "sellers", .shape = MIX_VIEWS_SHEET_SELLER, .parent = MIX_VIEWS_SHEET_BEST},
};

const rows_table mix_views_bar_table = {
    .columns = mix_views_bar_columns,
    .lists = mix_views_bar_lists,
    .shape = MIX_VIEWS_SHEET_NIGHT,
    .column_count = sizeof mix_views_bar_columns / sizeof mix_views_bar_columns[0],
    .list_count = sizeof mix_views_bar_lists / sizeof mix_views_bar_lists[0],
};
