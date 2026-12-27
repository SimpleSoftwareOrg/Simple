#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

static const rows_field knowhow_keep_page_fields[] = {
    {.name = "id", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "open", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_KEY_OPEN, .kind = ROWS_COLUMN_LINK,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open", .thing = "article"},
    {.name = "title", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Article"},
    {.name = "tags", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_KEY_TAGS, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Tags"},
    {.name = "changed", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_KEY_CHANGED, .kind = ROWS_COLUMN_DAY,
     .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Changed"},
    {.name = "version", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_KEY_VERSION, .kind = ROWS_COLUMN_NUMBER,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Version"},
    {.name = "end_words", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE, .key = KNOWHOW_COLUMNS_KEY_END_WORDS, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Status"},
    {.name = "words", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_NOTE, .key = KNOWHOW_COLUMNS_KEY_WORDS, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Note"},
    {.name = "words", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_LINE, .key = KNOWHOW_COLUMNS_KEY_WORDS, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Text"},
    {.name = "words", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_ALSO, .key = KNOWHOW_COLUMNS_KEY_WORDS, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Links"},
    {.name = "open", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_LINK, .key = KNOWHOW_COLUMNS_KEY_OPEN, .kind = ROWS_COLUMN_LINK,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open", .thing = "article"},
    {.name = "id", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_LINK, .key = KNOWHOW_COLUMNS_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "title", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_LINK, .key = KNOWHOW_COLUMNS_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "See also"},
    {.name = "open", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_WAY, .key = KNOWHOW_COLUMNS_KEY_OPEN, .kind = ROWS_COLUMN_LINK,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open", .thing = "article"},
    {.name = "id", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_WAY, .key = KNOWHOW_COLUMNS_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Place"},
    {.name = "title", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_WAY, .key = KNOWHOW_COLUMNS_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Where to"},
};

static const rows_list knowhow_keep_page_lists[] = {
    {.name = "notes", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_NOTE, .parent = KNOWHOW_COLUMNS_SHAPE_PAGE},
    {.name = "text", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_LINE, .parent = KNOWHOW_COLUMNS_SHAPE_PAGE},
    {.name = "also", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_ALSO, .parent = KNOWHOW_COLUMNS_SHAPE_PAGE},
    {.name = "links", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_LINK, .parent = KNOWHOW_COLUMNS_SHAPE_PAGE},
    {.name = "ways", .shape = KNOWHOW_COLUMNS_SHAPE_PAGE_WAY, .parent = KNOWHOW_COLUMNS_SHAPE_PAGE},
};

const rows_table knowhow_keep_page_table = {
    .columns = knowhow_keep_page_fields,
    .lists = knowhow_keep_page_lists,
    .shape = KNOWHOW_COLUMNS_SHAPE_PAGE,
    .column_count = sizeof knowhow_keep_page_fields / sizeof knowhow_keep_page_fields[0],
    .list_count = sizeof knowhow_keep_page_lists / sizeof knowhow_keep_page_lists[0]};
