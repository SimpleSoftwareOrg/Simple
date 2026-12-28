#include "apps/club/face/mine/src/mine_lead.h"

#include "lib/base/core/str.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

const rows_field mine_lead_columns[MINE_LEAD_COLUMNS] = {
    {.name = "id", .shape = MINE_LEAD_SHAPE_SHIFT, .key = MINE_LEAD_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "position", .shape = MINE_LEAD_SHAPE_SHIFT, .key = MINE_LEAD_KEY_POSITION, .kind = ROWS_COLUMN_WORDS,
     .label = "Position", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = MINE_LEAD_SHAPE_LEAD, .key = MINE_LEAD_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "title", .shape = MINE_LEAD_SHAPE_LEAD, .key = MINE_LEAD_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Event", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "day_words", .shape = MINE_LEAD_SHAPE_LEAD, .key = MINE_LEAD_KEY_DAY_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Day", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "time_words", .shape = MINE_LEAD_SHAPE_LEAD, .key = MINE_LEAD_KEY_TIME_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Time", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "position", .shape = MINE_LEAD_SHAPE_LEAD, .key = MINE_LEAD_KEY_POSITION, .kind = ROWS_COLUMN_WORDS,
     .label = "Position", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "to", .shape = MINE_LEAD_SHAPE_LEAD, .key = MINE_LEAD_KEY_LINK, .kind = ROWS_COLUMN_LINK,
     .label = "Open", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "text", .shape = MINE_LEAD_SHAPE_LEAD_NOTE, .key = MINE_LEAD_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Note", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = MINE_LEAD_SHAPE_HEAD, .key = MINE_LEAD_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = MINE_LEAD_SHAPE_LATER, .key = MINE_LEAD_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = MINE_LEAD_SHAPE_OPEN, .key = MINE_LEAD_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "title", .shape = MINE_LEAD_SHAPE_OPEN, .key = MINE_LEAD_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Event", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "day_words", .shape = MINE_LEAD_SHAPE_OPEN, .key = MINE_LEAD_KEY_DAY_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Day", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "time_words", .shape = MINE_LEAD_SHAPE_OPEN, .key = MINE_LEAD_KEY_TIME_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Time", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "position", .shape = MINE_LEAD_SHAPE_OPEN, .key = MINE_LEAD_KEY_POSITION, .kind = ROWS_COLUMN_WORDS,
     .label = "Position", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "to", .shape = MINE_LEAD_SHAPE_OPEN, .key = MINE_LEAD_KEY_LINK, .kind = ROWS_COLUMN_LINK,
     .label = "Open", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "id", .shape = MINE_LEAD_SHAPE_GONE, .key = MINE_LEAD_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "day_words", .shape = MINE_LEAD_SHAPE_GONE, .key = MINE_LEAD_KEY_DAY_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Day", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "time_words", .shape = MINE_LEAD_SHAPE_GONE, .key = MINE_LEAD_KEY_TIME_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Time", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "position", .shape = MINE_LEAD_SHAPE_GONE, .key = MINE_LEAD_KEY_POSITION, .kind = ROWS_COLUMN_WORDS,
     .label = "Position", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = MINE_LEAD_SHAPE_ERROR, .key = MINE_LEAD_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Note", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = MINE_LEAD_SHAPE_WARN, .key = MINE_LEAD_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Note", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
};

const rows_list mine_lead_lists[MINE_LEAD_LISTS] = {
    {.name = "lead", .shape = MINE_LEAD_SHAPE_LEAD, .parent = MINE_LEAD_SHAPE_SHIFT},
    {.name = "notes", .shape = MINE_LEAD_SHAPE_LEAD_NOTE, .parent = MINE_LEAD_SHAPE_LEAD},
    {.name = "head", .shape = MINE_LEAD_SHAPE_HEAD, .parent = MINE_LEAD_SHAPE_SHIFT},
    {.name = "later", .shape = MINE_LEAD_SHAPE_LATER, .parent = MINE_LEAD_SHAPE_SHIFT},
    {.name = "open", .shape = MINE_LEAD_SHAPE_OPEN, .parent = MINE_LEAD_SHAPE_LATER},
    {.name = "gone", .shape = MINE_LEAD_SHAPE_GONE, .parent = MINE_LEAD_SHAPE_LATER},
    {.name = "err", .shape = MINE_LEAD_SHAPE_ERROR, .parent = MINE_LEAD_SHAPE_LATER},
    {.name = "warn", .shape = MINE_LEAD_SHAPE_WARN, .parent = MINE_LEAD_SHAPE_LATER},
};

static const rows_field mine_lead_note_columns[] = {
    {.name = "text", .shape = VIEW_SHIFTS_SHAPE_MINE_NOTE, .key = VIEW_SHIFTS_KEY_NOTE_TEXT, .kind = ROWS_COLUMN_WORDS},
};

static const rows_table mine_lead_note_table = {.columns = mine_lead_note_columns, .shape = VIEW_SHIFTS_SHAPE_MINE_NOTE, .column_count = 1};

typedef struct mine_lead_place {
    const rows_data *data;
    rows_place row;
} mine_lead_place;

typedef struct mine_lead_copied {
    const char *name;
    uint8_t key;
    uint8_t reserved[7];
} mine_lead_copied;

static const mine_lead_copied mine_lead_words[MINE_LEAD_WORDS] = {
    {.name = "id", .key = MINE_LEAD_KEY_ROW},
    {.name = "day_words", .key = MINE_LEAD_KEY_DAY_WORDS},
    {.name = "time_words", .key = MINE_LEAD_KEY_TIME_WORDS},
    {.name = "position", .key = MINE_LEAD_KEY_POSITION},
};

static void mine_lead_copy(rows *builder, mine_lead_place from, const mine_lead_copied *cell) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t text = rows_data_text(from.data, from.row, core_str_from_cstr(cell->name), digits);
    if (text.len > 0) rows_text_data(builder, cell->key, text);
}

static bool mine_lead_is_open(mine_lead_place from) {
    char digits[ROWS_DIGITS_BYTES];
    return rows_data_text(from.data, from.row, core_str_from_cstr("to"), digits).len > 0;
}

static bool mine_lead_is_cancelled(mine_lead_place from) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t state = rows_data_text(from.data, from.row, core_str_from_cstr("state"), digits);
    return core_str_eq(state, core_str_from_cstr("cancelled"));
}

static bool mine_lead_can_lead(mine_lead_place from) {
    return mine_lead_is_open(from) && !mine_lead_is_cancelled(from);
}

static void mine_lead_copy_open(rows *builder, mine_lead_place from, uint16_t shape, bool open) {
    static const mine_lead_copied title = {.name = "title", .key = MINE_LEAD_KEY_TITLE};
    static const mine_lead_copied link = {.name = "to", .key = MINE_LEAD_KEY_LINK};
    rows_begin(builder, shape);
    for (uint32_t index = 0; index < MINE_LEAD_WORDS; index++) mine_lead_copy(builder, from, &mine_lead_words[index]);
    if (open) mine_lead_copy(builder, from, &title);
    if (open) mine_lead_copy(builder, from, &link);
}

static void mine_lead_emit_notes(rows *builder, mine_lead_place from, uint16_t normal_shape, bool cancelled) {
    rows_data notes;
    rows_place row = {0};
    bool first_note = true;
    static const mine_lead_copied words = {.name = "text", .key = MINE_LEAD_KEY_TEXT};
    if (from.row.end <= from.row.start || from.row.end > from.data->bytes) return;
    if (!rows_data_open(&notes, from.data->tail + from.row.start, from.row.end - from.row.start, &mine_lead_note_table)) return;
    while (rows_data_next(&notes, &row)) {
        rows_begin(builder, cancelled && first_note ? MINE_LEAD_SHAPE_ERROR : normal_shape);
        mine_lead_copy(builder, (mine_lead_place){.data = &notes, .row = row}, &words);
        first_note = false;
    }
}

static void mine_lead_emit_lead(rows *builder, mine_lead_place from) {
    rows_begin(builder, MINE_LEAD_SHAPE_SHIFT);
    rows_text_data(builder, MINE_LEAD_KEY_ROW, core_str_from_cstr("lead"));
    mine_lead_copy_open(builder, from, MINE_LEAD_SHAPE_LEAD, true);
    mine_lead_emit_notes(builder, from, MINE_LEAD_SHAPE_LEAD_NOTE, false);
}

static void mine_lead_emit_later_row(rows *builder, mine_lead_place from) {
    bool open = mine_lead_is_open(from);
    bool cancelled = mine_lead_is_cancelled(from);
    rows_begin(builder, MINE_LEAD_SHAPE_LATER);
    mine_lead_copy(builder, from, &mine_lead_words[0]);
    mine_lead_copy_open(builder, from, open ? MINE_LEAD_SHAPE_OPEN : MINE_LEAD_SHAPE_GONE, open);
    mine_lead_emit_notes(builder, from, MINE_LEAD_SHAPE_WARN, cancelled);
}

static bool mine_lead_find(const rows_data *shifts, rows_place *lead_row, uint32_t *lead_index, bool *has_later) {
    rows_place row = {0};
    uint32_t index = 0;
    *lead_row = (rows_place){0};
    *lead_index = 0;
    *has_later = false;
    while (rows_data_next(shifts, &row)) {
        if (mine_lead_can_lead((mine_lead_place){.data = shifts, .row = row})) {
            *lead_row = row;
            *lead_index = index;
            *has_later = index > 0 || rows_data_next(shifts, &row);
            return true;
        }
        index++;
    }
    *has_later = index > 0;
    return false;
}

static void mine_lead_put_later_head(rows *builder) {
    rows_begin(builder, MINE_LEAD_SHAPE_SHIFT);
    rows_text_data(builder, MINE_LEAD_KEY_ROW, core_str_from_cstr("later"));
    rows_begin(builder, MINE_LEAD_SHAPE_HEAD);
    rows_text_data(builder, MINE_LEAD_KEY_ROW, core_str_from_cstr("head"));
}

static uint32_t mine_lead_emit_later(rows *builder, const rows_data *shifts, bool has_lead, uint32_t lead_index) {
    rows_place row = {0};
    uint32_t index = 0;
    uint32_t emitted = 0;
    uint32_t dropped = 0;
    mine_lead_put_later_head(builder);
    while (rows_data_next(shifts, &row)) {
        bool skip = has_lead && index == lead_index;
        index++;
        if (skip) continue;
        if (emitted < MINE_LEAD_LATER_MAX) {
            mine_lead_emit_later_row(builder, (mine_lead_place){.data = shifts, .row = row});
            emitted++;
        } else {
            dropped++;
        }
    }
    return dropped;
}

void mine_lead_fill(rows *builder, const rows_data *shifts) {
    rows_place lead_row = {0};
    uint32_t lead_index = 0;
    bool has_later = false;
    uint32_t dropped = 0;
    if (builder == NULL || shifts == NULL || shifts->tail == NULL || shifts->table == NULL) return;
    bool has_lead = mine_lead_find(shifts, &lead_row, &lead_index, &has_later);
    if (has_lead) mine_lead_emit_lead(builder, (mine_lead_place){.data = shifts, .row = lead_row});
    if (has_later) dropped = mine_lead_emit_later(builder, shifts, has_lead, lead_index);
    uint64_t rest = rows_data_rest(shifts, (rows_place){.end = shifts->bytes}, shifts->table->shape);
    uint64_t total = rest <= UINT64_MAX - dropped ? rest + dropped : UINT64_MAX;
    rows_rest(builder, MINE_LEAD_SHAPE_SHIFT, total);
}
