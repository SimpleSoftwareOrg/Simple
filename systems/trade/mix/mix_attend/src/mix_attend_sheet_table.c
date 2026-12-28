#include "systems/trade/mix/mix_attend/src/mix_attend_sheet_part.h"

static const rows_field mix_attend_door_columns[] = {
    {.name = "id", .shape = MIX_ATTEND_SHEET_NIGHT, .key = MIX_ATTEND_SHEET_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Night"},
    {.name = "name", .shape = MIX_ATTEND_SHEET_TICKET, .key = MIX_ATTEND_SHEET_KEY_NAME, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Ticket"},
    {.name = "count_words", .shape = MIX_ATTEND_SHEET_TICKET, .key = MIX_ATTEND_SHEET_KEY_COUNT_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Count"},
    {.name = "amount", .shape = MIX_ATTEND_SHEET_TICKET, .key = MIX_ATTEND_SHEET_KEY_AMOUNT, .kind = ROWS_COLUMN_MONEY,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Amount"},
    {.name = "name", .shape = MIX_ATTEND_SHEET_GAP, .key = MIX_ATTEND_SHEET_KEY_NAME, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Difference"},
    {.name = "amount", .shape = MIX_ATTEND_SHEET_GAP, .key = MIX_ATTEND_SHEET_KEY_AMOUNT, .kind = ROWS_COLUMN_MONEY,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Amount"},
    {.name = "name", .shape = MIX_ATTEND_SHEET_COUNT, .key = MIX_ATTEND_SHEET_KEY_NAME, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Count of"},
    {.name = "count_words", .shape = MIX_ATTEND_SHEET_COUNT, .key = MIX_ATTEND_SHEET_KEY_COUNT_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Count"},
    {.name = "text", .shape = MIX_ATTEND_SHEET_NOTE, .key = MIX_ATTEND_SHEET_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "Note"},
};

static const rows_list mix_attend_door_lists[] = {
    {.name = "tickets", .shape = MIX_ATTEND_SHEET_TICKET, .parent = MIX_ATTEND_SHEET_NIGHT},
    {.name = "gaps", .shape = MIX_ATTEND_SHEET_GAP, .parent = MIX_ATTEND_SHEET_NIGHT},
    {.name = "counts", .shape = MIX_ATTEND_SHEET_COUNT, .parent = MIX_ATTEND_SHEET_NIGHT},
    {.name = "notes", .shape = MIX_ATTEND_SHEET_NOTE, .parent = MIX_ATTEND_SHEET_NIGHT},
};

const rows_table mix_attend_door_table = {
    .columns = mix_attend_door_columns,
    .lists = mix_attend_door_lists,
    .shape = MIX_ATTEND_SHEET_NIGHT,
    .column_count = sizeof mix_attend_door_columns / sizeof mix_attend_door_columns[0],
    .list_count = sizeof mix_attend_door_lists / sizeof mix_attend_door_lists[0],
};
