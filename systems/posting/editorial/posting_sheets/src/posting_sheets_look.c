#include "systems/posting/editorial/approval_look/approval_look.h"
#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

enum { SHEETS_LOOK_LINE_BYTES = 320, SHEETS_LOOK_ROW_BYTES = 512 };

enum { SHEETS_LOOK_ROWS_LINE_AND_MISSING = 2, SHEETS_LOOK_ROWS_SUM_LINE_AND_MISSING = 3 };

typedef struct sheets_look_note {
    posting_view_buf line;
    uint32_t number;
    char room[SHEETS_LOOK_LINE_BYTES];
} sheets_look_note;

static bool has_look_room(const rows *builder, uint32_t rows_wanted) {
    if (builder->overflow || builder->used > builder->capacity) return false;
    return builder->capacity - builder->used >= rows_wanted * SHEETS_LOOK_ROW_BYTES;
}

static posting_view_buf *begin_look_note(sheets_look_note *note) {
    note->line = (posting_view_buf){.data = note->room, .cap = sizeof note->room};
    return &note->line;
}

static void put_look_note(rows *builder, sheets_look_note *note) {
    static const char begin[] = "text_look_";
    char name[] = "text_look_00";
    posting_sheets_put_two_digits(name + sizeof begin - 1u, note->number);
    rows_begin(builder, POSTING_SHEETS_SHAPE_NOTE);
    rows_text(builder, POSTING_SHEETS_NOTE_KEY_ID, core_str_from_cstr(name));
    posting_sheets_put_sentence(builder, POSTING_SHEETS_NOTE_KEY_TEXT, (core_str_t){note->line.data, note->line.used});
    note->number += 1u;
}

static void put_missing(rows *builder, sheets_look_note *note, uint32_t missing) {
    posting_view_buf *line = begin_look_note(note);
    if (missing == 0u) return;
    posting_view_buf_cstr(line, "and ");
    posting_view_buf_u64(line, missing);
    posting_view_buf_cstr(line, missing == 1u ? " more place" : " more places");
    put_look_note(builder, note);
}

static void put_look_lines(rows *builder, const approval_look_text *look, sheets_look_note *note) {
    const uint32_t lines = approval_look_lines(look);
    uint32_t covered = 0u;
    for (uint32_t index = 0u; index < lines && has_look_room(builder, SHEETS_LOOK_ROWS_LINE_AND_MISSING); index++) {
        covered += approval_look_line(look, index, begin_look_note(note));
        put_look_note(builder, note);
    }
    put_missing(builder, note, approval_look_places(look->found) - covered);
}

void posting_sheets_put_look(rows *builder, const posting_columns_show *post, const posting_content_state *content,
                             text_look_out *look_room) {
    const text_look_ask ask = {.text = post->text};
    approval_look_text look = {.found = look_room, .text = post->text};
    sheets_look_note note = {.number = 0u};
    if (look_room == NULL || approval_look_places(look_room) == 0u) return;
    text_look_find(&ask, look_room);
    if (approval_look_places(look_room) == 0u || !has_look_room(builder, SHEETS_LOOK_ROWS_SUM_LINE_AND_MISSING)) return;
    if (content != NULL) look.own_address = posting_content_image_base(content);
    text_look_say_sum(look_room, begin_look_note(&note));
    put_look_note(builder, &note);
    put_look_lines(builder, &look, &note);
}
