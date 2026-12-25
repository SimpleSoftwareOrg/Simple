#include <stdint.h>

#include "systems/house/knowhow/knowhow_columns/src/knowhow_columns_internal.h"

static const rows_field knowhow_columns_list_fields[] = {
    {.name = "id", .shape = KNOWHOW_COLUMNS_SHAPE_ARTICLE, .key = KNOWHOW_COLUMNS_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "open", .shape = KNOWHOW_COLUMNS_SHAPE_ARTICLE, .key = KNOWHOW_COLUMNS_KEY_OPEN, .kind = ROWS_COLUMN_LINK,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open"},
    {.name = "title", .shape = KNOWHOW_COLUMNS_SHAPE_ARTICLE, .key = KNOWHOW_COLUMNS_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Article"},
    {.name = "tags", .shape = KNOWHOW_COLUMNS_SHAPE_ARTICLE, .key = KNOWHOW_COLUMNS_KEY_TAGS, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Tags"},
    {.name = "access", .shape = KNOWHOW_COLUMNS_SHAPE_ARTICLE, .key = KNOWHOW_COLUMNS_KEY_ACCESS, .kind = ROWS_COLUMN_STATE,
     .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "For"},
    {.name = "changed", .shape = KNOWHOW_COLUMNS_SHAPE_ARTICLE, .key = KNOWHOW_COLUMNS_KEY_CHANGED, .kind = ROWS_COLUMN_DAY,
     .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Changed"},
    {.name = "by", .shape = KNOWHOW_COLUMNS_SHAPE_ARTICLE, .key = KNOWHOW_COLUMNS_KEY_BY, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_STAFF, .label = "By"},
    {.name = "version", .shape = KNOWHOW_COLUMNS_SHAPE_ARTICLE, .key = KNOWHOW_COLUMNS_KEY_VERSION, .kind = ROWS_COLUMN_NUMBER,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Version"},
    {.name = "check", .shape = KNOWHOW_COLUMNS_SHAPE_ARTICLE, .key = KNOWHOW_COLUMNS_KEY_CHECK, .kind = ROWS_COLUMN_STATE,
     .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Checked"},
    {.name = "read", .shape = KNOWHOW_COLUMNS_SHAPE_ARTICLE, .key = KNOWHOW_COLUMNS_KEY_READ, .kind = ROWS_COLUMN_STATE,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Reading"},
    {.name = "for_whom", .shape = KNOWHOW_COLUMNS_SHAPE_ARTICLE, .key = KNOWHOW_COLUMNS_KEY_FOR_WHOM, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Required for"},
};

static const rows_field knowhow_columns_found_fields[] = {
    {.name = "id", .shape = KNOWHOW_COLUMNS_SHAPE_FOUND, .key = KNOWHOW_COLUMNS_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "open", .shape = KNOWHOW_COLUMNS_SHAPE_FOUND, .key = KNOWHOW_COLUMNS_KEY_OPEN, .kind = ROWS_COLUMN_LINK,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open"},
    {.name = "title", .shape = KNOWHOW_COLUMNS_SHAPE_FOUND, .key = KNOWHOW_COLUMNS_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Article"},
    {.name = "hits", .shape = KNOWHOW_COLUMNS_SHAPE_FOUND, .key = KNOWHOW_COLUMNS_KEY_HITS, .kind = ROWS_COLUMN_NUMBER,
     .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Found"},
    {.name = "snippet", .shape = KNOWHOW_COLUMNS_SHAPE_FOUND, .key = KNOWHOW_COLUMNS_KEY_SNIPPET, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Text"},
};

const rows_table knowhow_columns_list_table = {
    .columns = knowhow_columns_list_fields,
    .shape = KNOWHOW_COLUMNS_SHAPE_ARTICLE,
    .column_count = sizeof knowhow_columns_list_fields / sizeof knowhow_columns_list_fields[0],
};

const rows_table knowhow_columns_found_table = {
    .columns = knowhow_columns_found_fields,
    .shape = KNOWHOW_COLUMNS_SHAPE_FOUND,
    .column_count = sizeof knowhow_columns_found_fields / sizeof knowhow_columns_found_fields[0],
};
