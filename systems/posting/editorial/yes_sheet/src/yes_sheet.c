#include "systems/posting/editorial/yes_sheet/yes_sheet.h"

#include "systems/posting/editorial/posting_shapes/posting_shapes.h"
#include "systems/posting/editorial/posting_values/posting_values.h"
#include "systems/posting/editorial/yes_rows/yes_rows.h"

static const rows_field yes_sheet_columns[] = {
    {.name = "id", .shape = POSTING_SHEETS_SHAPE_APPROVAL, .key = POSTING_SHEETS_APPROVAL_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "yes", .shape = POSTING_SHEETS_SHAPE_APPROVAL, .key = POSTING_SHEETS_APPROVAL_KEY_YES, .kind = ROWS_COLUMN_STATE,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Yes"},
    {.name = "yes_words", .shape = POSTING_SHEETS_SHAPE_APPROVAL, .key = YES_SHEET_KEY_YES_WORDS, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .words_of = POSTING_SHEETS_APPROVAL_KEY_YES, .label = "Yes"},
    {.name = "person", .shape = POSTING_SHEETS_SHAPE_APPROVAL, .key = POSTING_SHEETS_APPROVAL_KEY_PERSON, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Person"},
    {.name = "at", .shape = POSTING_SHEETS_SHAPE_APPROVAL, .key = POSTING_SHEETS_APPROVAL_KEY_AT, .kind = ROWS_COLUMN_MOMENT,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "When"},
    {.name = "why", .shape = POSTING_SHEETS_SHAPE_APPROVAL, .key = POSTING_SHEETS_APPROVAL_KEY_WHY, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .whole = 1u, .label = "Why"},
};

const rows_table yes_sheet_table = {
    .columns = yes_sheet_columns,
    .shape = POSTING_SHEETS_SHAPE_APPROVAL,
    .column_count = sizeof yes_sheet_columns / sizeof yes_sheet_columns[0],
};

bool yes_sheet_parse_id(core_str_t text, uint8_t out[EDITORIAL_ID_BYTES]) {
    return posting_values_parse_hex_id(text, out);
}

core_str_t yes_sheet_words_of(core_str_t yes) {
    if (core_str_eq(yes, core_str_from_cstr("counts"))) return core_str_from_cstr("Approved");
    if (core_str_eq(yes, core_str_from_cstr("ended"))) return core_str_from_cstr("That approval no longer counts.");
    return core_str_from_cstr("Nobody has approved this text yet.");
}

static bool yes_sheet_words_put(rows *builder, uint32_t start) {
    rows_data data;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    core_str_t yes;
    if (builder->bytes == NULL || start >= builder->used) return false;
    if (!rows_data_open(&data, builder->bytes + start, builder->used - start, &yes_sheet_table)) return false;
    if (!rows_data_next(&data, &place)) return false;
    yes = rows_data_text(&data, place, core_str_from_cstr("yes"), digits);
    if (yes.ptr == NULL || yes.len == 0u) return false;
    rows_text(builder, YES_SHEET_KEY_YES_WORDS, yes_sheet_words_of(yes));
    return true;
}

static void yes_sheet_fill(rows *builder, const void *subject) {
    const yes_sheet_ask *ask = subject;
    const yes_rows_ask rows_ask = {.posts = ask->posts, .content = ask->content, .post_id = ask->post_id,
                                   .hides_person = ask->hides_person};
    const uint32_t start = builder->used;
    const uint16_t rows_before = builder->rows;
    yes_rows_put(builder, &rows_ask);
    if (builder->overflow || builder->rows == rows_before) return;
    (void)yes_sheet_words_put(builder, start);
}

bool yes_sheet_collect(const yes_sheet_ask *ask, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    const rows_reply reply = {.fill = yes_sheet_fill, .subject = ask};
    if (ask == NULL) return false;
    return rows_collect(&reply, place, capacity, bytes);
}
