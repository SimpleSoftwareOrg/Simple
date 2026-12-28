#include "apps/club/face/mine/mine.h"

#include "lib/base/core/parse.h"
#include "lib/base/core/str.h"
#include "lib/view/words/words.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

enum {
    MINE_NEXT_COLUMNS = 14,
    MINE_NEXT_LISTS = 4,
    MINE_NEXT_WORDS = 4,
    MINE_NEXT_ROWS_MAX = 40,
    MINE_NEXT_SHAPE_SHIFT = 1,
    MINE_NEXT_SHAPE_OPEN = 2,
    MINE_NEXT_SHAPE_OPEN_NOTE = 3,
    MINE_NEXT_SHAPE_GONE = 4,
    MINE_NEXT_SHAPE_GONE_NOTE = 5,
    MINE_NEXT_KEY_ROW = 1,
    MINE_NEXT_KEY_TITLE = 2,
    MINE_NEXT_KEY_DAY_WORDS = 3,
    MINE_NEXT_KEY_TIME_WORDS = 4,
    MINE_NEXT_KEY_POSITION = 5,
    MINE_NEXT_KEY_TO = 6,
    MINE_NEXT_KEY_TEXT = 7
};

typedef struct mine_next_place {
    const rows_data *data;
    rows_place row;
} mine_next_place;

typedef struct mine_next_cell {
    const char *name;
    uint8_t key;
    uint8_t reserved[7];
} mine_next_cell;

static const rows_field mine_next_columns[MINE_NEXT_COLUMNS] = {
    {.name = "id", .shape = MINE_NEXT_SHAPE_SHIFT, .key = MINE_NEXT_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "position", .shape = MINE_NEXT_SHAPE_SHIFT, .key = MINE_NEXT_KEY_POSITION, .kind = ROWS_COLUMN_WORDS,
     .label = "Position", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = MINE_NEXT_SHAPE_OPEN, .key = MINE_NEXT_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "title", .shape = MINE_NEXT_SHAPE_OPEN, .key = MINE_NEXT_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Event", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "day_words", .shape = MINE_NEXT_SHAPE_OPEN, .key = MINE_NEXT_KEY_DAY_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Day", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "time_words", .shape = MINE_NEXT_SHAPE_OPEN, .key = MINE_NEXT_KEY_TIME_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Time", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "position", .shape = MINE_NEXT_SHAPE_OPEN, .key = MINE_NEXT_KEY_POSITION, .kind = ROWS_COLUMN_WORDS,
     .label = "Position", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "to", .shape = MINE_NEXT_SHAPE_OPEN, .key = MINE_NEXT_KEY_TO, .kind = ROWS_COLUMN_LINK,
     .label = "Open", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "text", .shape = MINE_NEXT_SHAPE_OPEN_NOTE, .key = MINE_NEXT_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Note", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = MINE_NEXT_SHAPE_GONE, .key = MINE_NEXT_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "day_words", .shape = MINE_NEXT_SHAPE_GONE, .key = MINE_NEXT_KEY_DAY_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Day", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "time_words", .shape = MINE_NEXT_SHAPE_GONE, .key = MINE_NEXT_KEY_TIME_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Time", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "position", .shape = MINE_NEXT_SHAPE_GONE, .key = MINE_NEXT_KEY_POSITION, .kind = ROWS_COLUMN_WORDS,
     .label = "Position", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = MINE_NEXT_SHAPE_GONE_NOTE, .key = MINE_NEXT_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Note", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
};

static const rows_list mine_next_lists[MINE_NEXT_LISTS] = {
    {.name = "open", .shape = MINE_NEXT_SHAPE_OPEN, .parent = MINE_NEXT_SHAPE_SHIFT},
    {.name = "open_notes", .shape = MINE_NEXT_SHAPE_OPEN_NOTE, .parent = MINE_NEXT_SHAPE_OPEN},
    {.name = "gone", .shape = MINE_NEXT_SHAPE_GONE, .parent = MINE_NEXT_SHAPE_SHIFT},
    {.name = "gone_notes", .shape = MINE_NEXT_SHAPE_GONE_NOTE, .parent = MINE_NEXT_SHAPE_GONE},
};

const rows_table mine_next_table = {
    .columns = mine_next_columns,
    .lists = mine_next_lists,
    .shape = MINE_NEXT_SHAPE_SHIFT,
    .column_count = MINE_NEXT_COLUMNS,
    .list_count = MINE_NEXT_LISTS,
};

static const mine_next_cell mine_next_words[MINE_NEXT_WORDS] = {
    {.name = "id", .key = MINE_NEXT_KEY_ROW},
    {.name = "day_words", .key = MINE_NEXT_KEY_DAY_WORDS},
    {.name = "time_words", .key = MINE_NEXT_KEY_TIME_WORDS},
    {.name = "position", .key = MINE_NEXT_KEY_POSITION},
};

static const rows_field mine_next_note_columns[] = {
    {.name = "text", .shape = VIEW_SHIFTS_SHAPE_MINE_NOTE, .key = VIEW_SHIFTS_KEY_NOTE_TEXT, .kind = ROWS_COLUMN_WORDS},
};

static const rows_table mine_next_note_table = {
    .columns = mine_next_note_columns,
    .shape = VIEW_SHIFTS_SHAPE_MINE_NOTE,
    .column_count = 1,
};

static void mine_next_copy(rows *builder, mine_next_place from, const mine_next_cell *cell) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t text = rows_data_text(from.data, from.row, core_str_from_cstr(cell->name), digits);
    if (text.len > 0u) rows_text_data(builder, cell->key, text);
}

static void mine_next_notes(rows *builder, mine_next_place from, uint16_t shape) {
    rows_data notes;
    rows_place row = {0};
    static const mine_next_cell words = {.name = "text", .key = MINE_NEXT_KEY_TEXT};
    if (from.row.end <= from.row.start || from.row.end > from.data->bytes) return;
    if (!rows_data_open(&notes, from.data->tail + from.row.start, from.row.end - from.row.start, &mine_next_note_table)) {
        return;
    }
    for (uint32_t index = 0u; index < MINE_NEXT_ROWS_MAX && rows_data_next(&notes, &row); index++) {
        rows_begin(builder, shape);
        mine_next_copy(builder, (mine_next_place){.data = &notes, .row = row}, &words);
    }
}

static void mine_next_emit(rows *builder, mine_next_place from) {
    char digits[ROWS_DIGITS_BYTES];
    static const mine_next_cell title = {.name = "title", .key = MINE_NEXT_KEY_TITLE};
    static const mine_next_cell link = {.name = "to", .key = MINE_NEXT_KEY_TO};
    bool open = rows_data_text(from.data, from.row, core_str_from_cstr(link.name), digits).len > 0u;
    rows_begin(builder, MINE_NEXT_SHAPE_SHIFT);
    mine_next_copy(builder, from, &mine_next_words[0]);
    mine_next_copy(builder, from, &mine_next_words[MINE_NEXT_WORDS - 1]);
    rows_begin(builder, open ? MINE_NEXT_SHAPE_OPEN : MINE_NEXT_SHAPE_GONE);
    for (uint32_t index = 0u; index < MINE_NEXT_WORDS; index++) mine_next_copy(builder, from, &mine_next_words[index]);
    if (open) mine_next_copy(builder, from, &title);
    if (open) mine_next_copy(builder, from, &link);
    mine_next_notes(builder, from, open ? MINE_NEXT_SHAPE_OPEN_NOTE : MINE_NEXT_SHAPE_GONE_NOTE);
}

static bool mine_next_night_after(const rows_data *shifts, rows_place row, int32_t tonight, uint64_t *night_out) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t text = rows_data_text(shifts, row, core_str_from_cstr("night"), digits);
    uint64_t parsed = 0u;
    if (tonight < 0 || text.len == 0u || !core_parse_u64(text, &parsed)) return false;
    if (parsed <= (uint64_t)tonight) return false;
    *night_out = parsed;
    return true;
}

void mine_next_fill(rows *builder, const rows_data *shifts, int64_t now_utc) {
    int32_t tonight = words_shown_day(now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    rows_place row = {0};
    rows_place best = {0};
    uint64_t best_night = 0u;
    bool found = false;
    if (builder == NULL || shifts == NULL || shifts->table == NULL) return;
    for (uint32_t index = 0u; index < MINE_NEXT_ROWS_MAX && rows_data_next(shifts, &row); index++) {
        uint64_t night = 0u;
        if (!mine_next_night_after(shifts, row, tonight, &night)) continue;
        if (found && night >= best_night) continue;
        best = row;
        best_night = night;
        found = true;
    }
    if (found) mine_next_emit(builder, (mine_next_place){.data = shifts, .row = best});
}
