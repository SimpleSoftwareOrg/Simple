#include "apps/club/face/keycard/src/keycard_internal.h"

static const rows_field keycard_columns[] = {
    {.name = "id", .shape = KEYCARD_SHAPE_CARD, .key = KEYCARD_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "title", .shape = KEYCARD_SHAPE_CARD, .key = KEYCARD_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Keys", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = KEYCARD_SHAPE_CARD, .key = KEYCARD_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "What it means", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "go", .shape = KEYCARD_SHAPE_CARD, .key = KEYCARD_KEY_GO, .kind = ROWS_COLUMN_WORDS,
     .label = "What to do", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "key_1", .shape = KEYCARD_SHAPE_CARD, .key = KEYCARD_KEY_ADD, .kind = ROWS_COLUMN_WORDS,
     .label = "Key", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "key_2", .shape = KEYCARD_SHAPE_CARD, .key = KEYCARD_KEY_ADD_SECOND, .kind = ROWS_COLUMN_WORDS,
     .label = "Key", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "key_3", .shape = KEYCARD_SHAPE_CARD, .key = KEYCARD_KEY_ADD_THIRD, .kind = ROWS_COLUMN_WORDS,
     .label = "Key", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "there", .shape = KEYCARD_SHAPE_CARD, .key = KEYCARD_KEY_LINE, .kind = ROWS_COLUMN_WORDS,
     .label = "Keys", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
};

const rows_table keycard_table = {
    .columns = keycard_columns,
    .shape = KEYCARD_SHAPE_CARD,
    .column_count = sizeof keycard_columns / sizeof keycard_columns[0],
};
