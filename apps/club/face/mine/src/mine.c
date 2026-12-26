#include "apps/club/face/mine/mine.h"

#include "lib/base/core/str.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

enum { MINE_COLUMNS = 14, MINE_LISTS = 4, MINE_WORDS = 4 };
enum { MINE_SHAPE_SHIFT = 1, MINE_SHAPE_OPEN = 2, MINE_SHAPE_OPEN_NOTE = 3, MINE_SHAPE_GONE = 4, MINE_SHAPE_GONE_NOTE = 5 };
enum {
    MINE_KEY_ROW = 1,
    MINE_KEY_TITLE = 2,
    MINE_KEY_DAY_WORDS = 3,
    MINE_KEY_TIME_WORDS = 4,
    MINE_KEY_POSITION = 5,
    MINE_KEY_TO = 6,
    MINE_KEY_TEXT = 7
};

static const rows_field mine_columns[MINE_COLUMNS] = {
    {.name = "id", .shape = MINE_SHAPE_SHIFT, .key = MINE_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "position", .shape = MINE_SHAPE_SHIFT, .key = MINE_KEY_POSITION, .kind = ROWS_COLUMN_WORDS,
     .label = "Position", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = MINE_SHAPE_OPEN, .key = MINE_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "title", .shape = MINE_SHAPE_OPEN, .key = MINE_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Event", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "day_words", .shape = MINE_SHAPE_OPEN, .key = MINE_KEY_DAY_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Day", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "time_words", .shape = MINE_SHAPE_OPEN, .key = MINE_KEY_TIME_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Time", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "position", .shape = MINE_SHAPE_OPEN, .key = MINE_KEY_POSITION, .kind = ROWS_COLUMN_WORDS,
     .label = "Position", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "to", .shape = MINE_SHAPE_OPEN, .key = MINE_KEY_TO, .kind = ROWS_COLUMN_LINK,
     .label = "Open", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "text", .shape = MINE_SHAPE_OPEN_NOTE, .key = MINE_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Note", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = MINE_SHAPE_GONE, .key = MINE_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "day_words", .shape = MINE_SHAPE_GONE, .key = MINE_KEY_DAY_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Day", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "time_words", .shape = MINE_SHAPE_GONE, .key = MINE_KEY_TIME_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Time", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "position", .shape = MINE_SHAPE_GONE, .key = MINE_KEY_POSITION, .kind = ROWS_COLUMN_WORDS,
     .label = "Position", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = MINE_SHAPE_GONE_NOTE, .key = MINE_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Note", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
};

static const rows_list mine_lists[MINE_LISTS] = {
    {.name = "open", .shape = MINE_SHAPE_OPEN, .parent = MINE_SHAPE_SHIFT},
    {.name = "open_notes", .shape = MINE_SHAPE_OPEN_NOTE, .parent = MINE_SHAPE_OPEN},
    {.name = "gone", .shape = MINE_SHAPE_GONE, .parent = MINE_SHAPE_SHIFT},
    {.name = "gone_notes", .shape = MINE_SHAPE_GONE_NOTE, .parent = MINE_SHAPE_GONE},
};

const rows_table mine_table = {
    .columns = mine_columns, .lists = mine_lists, .shape = MINE_SHAPE_SHIFT, .column_count = MINE_COLUMNS, .list_count = MINE_LISTS};

static const rows_field mine_note_columns[] = {
    {.name = "text", .shape = VIEW_SHIFTS_SHAPE_MINE_NOTE, .key = VIEW_SHIFTS_KEY_NOTE_TEXT, .kind = ROWS_COLUMN_WORDS},
};

static const rows_table mine_note_table = {.columns = mine_note_columns, .shape = VIEW_SHIFTS_SHAPE_MINE_NOTE, .column_count = 1};

typedef struct mine_place {
    const rows_data *data;
    rows_place row;
} mine_place;

typedef struct mine_copied {
    const char *name;
    uint8_t key;
    uint8_t reserved[7];
} mine_copied;

static const mine_copied mine_words[MINE_WORDS] = {
    {.name = "id", .key = MINE_KEY_ROW},
    {.name = "day_words", .key = MINE_KEY_DAY_WORDS},
    {.name = "time_words", .key = MINE_KEY_TIME_WORDS},
    {.name = "position", .key = MINE_KEY_POSITION},
};

static void mine_copy(rows *builder, mine_place from, const mine_copied *cell) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t text = rows_data_text(from.data, from.row, core_str_from_cstr(cell->name), digits);
    if (text.len > 0) rows_text_data(builder, cell->key, text);
}

static void mine_notes(rows *builder, mine_place from, uint16_t shape) {
    rows_data notes;
    rows_place row = {0};
    static const mine_copied words = {.name = "text", .key = MINE_KEY_TEXT};
    if (!rows_data_open(&notes, from.data->tail + from.row.start, from.row.end - from.row.start, &mine_note_table)) return;
    while (rows_data_next(&notes, &row)) {
        rows_begin(builder, shape);
        mine_copy(builder, (mine_place){.data = &notes, .row = row}, &words);
    }
}

static void mine_shift(rows *builder, mine_place from) {
    char digits[ROWS_DIGITS_BYTES];
    static const mine_copied title = {.name = "title", .key = MINE_KEY_TITLE};
    static const mine_copied link = {.name = "to", .key = MINE_KEY_TO};
    bool open = rows_data_text(from.data, from.row, core_str_from_cstr(link.name), digits).len > 0;
    rows_begin(builder, MINE_SHAPE_SHIFT);
    mine_copy(builder, from, &mine_words[0]);
    mine_copy(builder, from, &mine_words[MINE_WORDS - 1]);
    rows_begin(builder, open ? MINE_SHAPE_OPEN : MINE_SHAPE_GONE);
    for (uint32_t index = 0; index < MINE_WORDS; index++) mine_copy(builder, from, &mine_words[index]);
    if (open) mine_copy(builder, from, &title);
    if (open) mine_copy(builder, from, &link);
    mine_notes(builder, from, open ? MINE_SHAPE_OPEN_NOTE : MINE_SHAPE_GONE_NOTE);
}

void mine_fill(rows *builder, const rows_data *shifts) {
    rows_place row = {0};
    while (rows_data_next(shifts, &row)) mine_shift(builder, (mine_place){.data = shifts, .row = row});
    rows_rest(builder, MINE_SHAPE_SHIFT, rows_data_rest(shifts, (rows_place){.end = shifts->bytes}, shifts->table->shape));
}
