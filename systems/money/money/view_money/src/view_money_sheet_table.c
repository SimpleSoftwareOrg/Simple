#include "systems/money/money/view_money/src/view_money_sheet_part.h"

static const rows_field night_columns[] = {
    {.name = "id", .shape = VIEW_MONEY_SHEET_ROW_NIGHT, .key = VIEW_MONEY_SHEET_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_MONEY, .label = "Night"},
    {.name = "day_words", .shape = VIEW_MONEY_SHEET_ROW_NIGHT, .key = VIEW_MONEY_SHEET_KEY_DAY,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Day"},
    {.name = "amount", .shape = VIEW_MONEY_SHEET_ROW_TOTAL, .key = VIEW_MONEY_SHEET_KEY_AMOUNT,
     .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Income"},
    {.name = "text", .shape = VIEW_MONEY_SHEET_ROW_TOTAL, .key = VIEW_MONEY_SHEET_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "About"},
    {.name = "name", .shape = VIEW_MONEY_SHEET_ROW_PART, .key = VIEW_MONEY_SHEET_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Part"},
    {.name = "amount", .shape = VIEW_MONEY_SHEET_ROW_PART, .key = VIEW_MONEY_SHEET_KEY_AMOUNT,
     .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Amount"},
    {.name = "text", .shape = VIEW_MONEY_SHEET_ROW_PAID, .key = VIEW_MONEY_SHEET_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Paid"},
    {.name = "name", .shape = VIEW_MONEY_SHEET_ROW_TIP, .key = VIEW_MONEY_SHEET_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Tips"},
    {.name = "amount", .shape = VIEW_MONEY_SHEET_ROW_TIP, .key = VIEW_MONEY_SHEET_KEY_AMOUNT,
     .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Amount"},
    {.name = "text", .shape = VIEW_MONEY_SHEET_ROW_NOTE, .key = VIEW_MONEY_SHEET_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Note"},
    {.name = "id", .shape = VIEW_MONEY_SHEET_ROW_MORE, .key = VIEW_MONEY_SHEET_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_MONEY, .label = "Night"},
    {.name = "open", .shape = VIEW_MONEY_SHEET_ROW_MORE, .key = VIEW_MONEY_SHEET_KEY_OPEN, .kind = ROWS_COLUMN_LINK,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Open", .thing = "money_night"},
    {.name = "words", .shape = VIEW_MONEY_SHEET_ROW_MORE, .key = VIEW_MONEY_SHEET_KEY_WORDS, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Way"},
};

static const rows_list night_lists[] = {
    {.name = "total", .shape = VIEW_MONEY_SHEET_ROW_TOTAL, .parent = VIEW_MONEY_SHEET_ROW_NIGHT},
    {.name = "parts", .shape = VIEW_MONEY_SHEET_ROW_PART, .parent = VIEW_MONEY_SHEET_ROW_NIGHT},
    {.name = "paid", .shape = VIEW_MONEY_SHEET_ROW_PAID, .parent = VIEW_MONEY_SHEET_ROW_NIGHT},
    {.name = "tips", .shape = VIEW_MONEY_SHEET_ROW_TIP, .parent = VIEW_MONEY_SHEET_ROW_NIGHT},
    {.name = "notes", .shape = VIEW_MONEY_SHEET_ROW_NOTE, .parent = VIEW_MONEY_SHEET_ROW_NIGHT},
    {.name = "more", .shape = VIEW_MONEY_SHEET_ROW_MORE, .parent = VIEW_MONEY_SHEET_ROW_NIGHT},
};

const rows_table view_money_sheet_night_table = {
    .columns = night_columns,
    .lists = night_lists,
    .shape = VIEW_MONEY_SHEET_ROW_NIGHT,
    .column_count = sizeof night_columns / sizeof night_columns[0],
    .list_count = sizeof night_lists / sizeof night_lists[0],
};

static const rows_field tips_columns[] = {
    {.name = "id", .shape = VIEW_MONEY_SHEET_ROW_NIGHT, .key = VIEW_MONEY_SHEET_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_PAY, .label = "Night"},
    {.name = "day_words", .shape = VIEW_MONEY_SHEET_ROW_NIGHT, .key = VIEW_MONEY_SHEET_KEY_DAY,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Day"},
    {.name = "name", .shape = VIEW_MONEY_SHEET_ROW_TIP, .key = VIEW_MONEY_SHEET_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Tips"},
    {.name = "amount", .shape = VIEW_MONEY_SHEET_ROW_TIP, .key = VIEW_MONEY_SHEET_KEY_AMOUNT,
     .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Amount"},
    {.name = "text", .shape = VIEW_MONEY_SHEET_ROW_NOTE, .key = VIEW_MONEY_SHEET_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Note"},
};

static const rows_list tips_lists[] = {
    {.name = "tips", .shape = VIEW_MONEY_SHEET_ROW_TIP, .parent = VIEW_MONEY_SHEET_ROW_NIGHT},
    {.name = "notes", .shape = VIEW_MONEY_SHEET_ROW_NOTE, .parent = VIEW_MONEY_SHEET_ROW_NIGHT},
};

const rows_table view_money_sheet_tips_table = {
    .columns = tips_columns,
    .lists = tips_lists,
    .shape = VIEW_MONEY_SHEET_ROW_NIGHT,
    .column_count = sizeof tips_columns / sizeof tips_columns[0],
    .list_count = sizeof tips_lists / sizeof tips_lists[0],
};
