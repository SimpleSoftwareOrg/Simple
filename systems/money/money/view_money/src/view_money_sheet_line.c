#include <stdint.h>

#include "lib/view/face/face_words.h"
#include "systems/money/money/view_money/src/view_money_sheet_part.h"

void view_money_sheet_line_open(view_money_sheet_line *line) {
    (void)core_buf_init(&line->out, line->place, sizeof line->place);
}

void view_money_sheet_line_words(view_money_sheet_line *line, const char *words) {
    core_buf_put_str(&line->out, core_str_from_cstr(words));
}

void view_money_sheet_line_money(view_money_sheet_line *line, int64_t cents) {
    face_words words = {0};
    core_buf_put_str(&line->out, face_words_money(&words, cents));
}

void view_money_sheet_line_put(rows *builder, uint16_t shape, const view_money_sheet_line *line) {
    rows_begin(builder, shape);
    rows_text(builder, VIEW_MONEY_SHEET_KEY_TEXT, core_buf_str(&line->out));
}

void view_money_sheet_put_words(rows *builder, uint8_t key, const char *words) {
    rows_text(builder, key, core_str_from_cstr(words));
}

void view_money_sheet_put_note(rows *builder, const char *words) {
    rows_begin(builder, VIEW_MONEY_SHEET_ROW_NOTE);
    view_money_sheet_put_words(builder, VIEW_MONEY_SHEET_KEY_TEXT, words);
}

void view_money_sheet_put_named(rows *builder, uint16_t shape, const char *name, int64_t cents) {
    rows_begin(builder, shape);
    view_money_sheet_put_words(builder, VIEW_MONEY_SHEET_KEY_NAME, name);
    rows_cents(builder, VIEW_MONEY_SHEET_KEY_AMOUNT, cents);
}
