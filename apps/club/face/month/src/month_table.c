#include "apps/club/face/month/src/month_internal.h"

enum { MONTH_COLUMNS = 13, MONTH_LISTS = 2 };

static const rows_field month_columns[MONTH_COLUMNS] = {
    {.name = "id", .shape = MONTH_SHAPE_MONTH, .key = MONTH_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Month", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "headline", .shape = MONTH_SHAPE_MONTH, .key = MONTH_KEY_HEADLINE, .kind = ROWS_COLUMN_WORDS,
     .label = "Coming", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "today", .shape = MONTH_SHAPE_MONTH, .key = MONTH_KEY_TODAY, .kind = ROWS_COLUMN_WORDS,
     .label = "Today", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "chosen", .shape = MONTH_SHAPE_MONTH, .key = MONTH_KEY_CHOSEN, .kind = ROWS_COLUMN_WORDS,
     .label = "Chosen", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "empty_words", .shape = MONTH_SHAPE_MONTH, .key = MONTH_KEY_EMPTY_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Empty", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = MONTH_SHAPE_ENTRY, .key = MONTH_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Event", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "day", .shape = MONTH_SHAPE_ENTRY, .key = MONTH_KEY_DAY, .kind = ROWS_COLUMN_WORDS,
     .label = "Day", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = MONTH_SHAPE_ENTRY, .key = MONTH_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Event", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "time", .shape = MONTH_SHAPE_ENTRY, .key = MONTH_KEY_TIME, .kind = ROWS_COLUMN_WORDS,
     .label = "Time", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "state", .shape = MONTH_SHAPE_ENTRY, .key = MONTH_KEY_STATE, .kind = ROWS_COLUMN_WORDS,
     .label = "Status", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "to", .shape = MONTH_SHAPE_ENTRY, .key = MONTH_KEY_TO, .kind = ROWS_COLUMN_LINK,
     .label = "Open", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "id", .shape = MONTH_SHAPE_TROUBLE, .key = MONTH_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Notice", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = MONTH_SHAPE_TROUBLE, .key = MONTH_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Notice", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
};

static const rows_list month_lists[MONTH_LISTS] = {
    {.name = "entries", .shape = MONTH_SHAPE_ENTRY, .parent = MONTH_SHAPE_MONTH},
    {.name = "troubles", .shape = MONTH_SHAPE_TROUBLE, .parent = MONTH_SHAPE_MONTH},
};

const rows_table month_table = {
    .columns = month_columns,
    .lists = month_lists,
    .shape = MONTH_SHAPE_MONTH,
    .column_count = MONTH_COLUMNS,
    .list_count = MONTH_LISTS,
};
