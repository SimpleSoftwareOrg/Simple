#include "systems/money/money/night_sheet/src/night_sheet_part.h"

static const rows_field income_columns[] = {
    {.name = "id", .shape = NIGHT_SHEET_ROW_NIGHT, .key = NIGHT_SHEET_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_MONEY, .label = "Night"},
    {.name = "day_words", .shape = NIGHT_SHEET_ROW_NIGHT, .key = NIGHT_SHEET_KEY_DAY,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Day"},
    {.name = "amount", .shape = NIGHT_SHEET_ROW_TOTAL, .key = NIGHT_SHEET_KEY_AMOUNT,
     .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Income"},
    {.name = "text", .shape = NIGHT_SHEET_ROW_TOTAL, .key = NIGHT_SHEET_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "About"},
    {.name = "name", .shape = NIGHT_SHEET_ROW_PART, .key = NIGHT_SHEET_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Part"},
    {.name = "amount", .shape = NIGHT_SHEET_ROW_PART, .key = NIGHT_SHEET_KEY_AMOUNT,
     .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Amount"},
    {.name = "text", .shape = NIGHT_SHEET_ROW_PAID, .key = NIGHT_SHEET_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Paid"},
    {.name = "name", .shape = NIGHT_SHEET_ROW_TIP, .key = NIGHT_SHEET_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Tips"},
    {.name = "amount", .shape = NIGHT_SHEET_ROW_TIP, .key = NIGHT_SHEET_KEY_AMOUNT,
     .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Amount"},
    {.name = "text", .shape = NIGHT_SHEET_ROW_NOTE, .key = NIGHT_SHEET_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Note"},
};

static const rows_list income_lists[] = {
    {.name = "total", .shape = NIGHT_SHEET_ROW_TOTAL, .parent = NIGHT_SHEET_ROW_NIGHT},
    {.name = "parts", .shape = NIGHT_SHEET_ROW_PART, .parent = NIGHT_SHEET_ROW_NIGHT},
    {.name = "paid", .shape = NIGHT_SHEET_ROW_PAID, .parent = NIGHT_SHEET_ROW_NIGHT},
    {.name = "tips", .shape = NIGHT_SHEET_ROW_TIP, .parent = NIGHT_SHEET_ROW_NIGHT},
    {.name = "notes", .shape = NIGHT_SHEET_ROW_NOTE, .parent = NIGHT_SHEET_ROW_NIGHT},
};

const rows_table night_sheet_income_table = {
    .columns = income_columns,
    .lists = income_lists,
    .shape = NIGHT_SHEET_ROW_NIGHT,
    .column_count = sizeof income_columns / sizeof income_columns[0],
    .list_count = sizeof income_lists / sizeof income_lists[0],
};

static const rows_field shifts_columns[] = {
    {.name = "id", .shape = NIGHT_SHEET_ROW_NIGHT, .key = NIGHT_SHEET_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Night"},
    {.name = "day_words", .shape = NIGHT_SHEET_ROW_NIGHT, .key = NIGHT_SHEET_KEY_DAY,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Day"},
    {.name = "position", .shape = NIGHT_SHEET_ROW_SHIFT, .key = NIGHT_SHEET_KEY_POSITION,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Position"},
    {.name = "person", .shape = NIGHT_SHEET_ROW_SHIFT, .key = NIGHT_SHEET_KEY_PERSON,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Person"},
    {.name = "time_words", .shape = NIGHT_SHEET_ROW_SHIFT, .key = NIGHT_SHEET_KEY_TIME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Time"},
    {.name = "pay_words", .shape = NIGHT_SHEET_ROW_SHIFT, .key = NIGHT_SHEET_KEY_PAY,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Pay"},
    {.name = "name", .shape = NIGHT_SHEET_ROW_TOTAL, .key = NIGHT_SHEET_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Sum"},
    {.name = "amount", .shape = NIGHT_SHEET_ROW_TOTAL, .key = NIGHT_SHEET_KEY_AMOUNT,
     .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Amount"},
    {.name = "name", .shape = NIGHT_SHEET_ROW_REMAINS, .key = NIGHT_SHEET_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Sum"},
    {.name = "amount", .shape = NIGHT_SHEET_ROW_REMAINS, .key = NIGHT_SHEET_KEY_AMOUNT,
     .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Amount"},
    {.name = "text", .shape = NIGHT_SHEET_ROW_REMAINS, .key = NIGHT_SHEET_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "About"},
    {.name = "text", .shape = NIGHT_SHEET_ROW_NOTE, .key = NIGHT_SHEET_KEY_TEXT,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Note"},
};

static const rows_list shifts_lists[] = {
    {.name = "shifts", .shape = NIGHT_SHEET_ROW_SHIFT, .parent = NIGHT_SHEET_ROW_NIGHT},
    {.name = "total", .shape = NIGHT_SHEET_ROW_TOTAL, .parent = NIGHT_SHEET_ROW_NIGHT},
    {.name = "remains", .shape = NIGHT_SHEET_ROW_REMAINS, .parent = NIGHT_SHEET_ROW_NIGHT},
    {.name = "notes", .shape = NIGHT_SHEET_ROW_NOTE, .parent = NIGHT_SHEET_ROW_NIGHT},
};

const rows_table night_sheet_shifts_table = {
    .columns = shifts_columns,
    .lists = shifts_lists,
    .shape = NIGHT_SHEET_ROW_NIGHT,
    .column_count = sizeof shifts_columns / sizeof shifts_columns[0],
    .list_count = sizeof shifts_lists / sizeof shifts_lists[0],
};
