#include <string.h>

#include "systems/outside/d1/d1_row/src/d1_row_part.h"

static const uint16_t text_max[D1_ROW_TEXTS] = {D1_ROW_GUEST_MAX, D1_ROW_PHONE_MAX, D1_ROW_EMAIL_MAX, D1_ROW_NOTES_MAX,
                                                D1_ROW_REASON_MAX};
static const uint16_t text_room_at[D1_ROW_TEXTS] = {
    0, D1_ROW_GUEST_MAX, D1_ROW_GUEST_MAX + D1_ROW_PHONE_MAX, D1_ROW_GUEST_MAX + D1_ROW_PHONE_MAX + D1_ROW_EMAIL_MAX,
    D1_ROW_GUEST_MAX + D1_ROW_PHONE_MAX + D1_ROW_EMAIL_MAX + D1_ROW_NOTES_MAX};

_Static_assert(D1_ROW_GUEST_MAX + D1_ROW_PHONE_MAX + D1_ROW_EMAIL_MAX + D1_ROW_NOTES_MAX + D1_ROW_REASON_MAX ==
                   D1_ROW_TEXT_ROOM,
               "the text room holds every reservation text at its most");

uint8_t d1_row_small(uint64_t count) {
    uint8_t small = 0;
    while (small < count && small < UINT8_MAX) small++;
    return small;
}

core_str_t d1_row_text(const d1_row *row, size_t field) {
    return (core_str_t){row->text + text_room_at[field], row->text_len[field]};
}

static bool text_or_null(const jpull_tok_t *tok, core_str_t *text) {
    *text = (core_str_t){NULL, 0};
    if (tok->kind == JP_NULL) return true;
    if (tok->kind != JP_STRING || tok->overlong) return false;
    if (tok->text.len > 0 && memchr(tok->text.ptr, '\0', tok->text.len) != NULL) return false;
    *text = tok->text;
    return true;
}

bool d1_row_text_decode(d1_row *row, const jpull_tok_t *tok, size_t field) {
    char *room = row->text + text_room_at[field];
    core_str_t text, cut;
    uint16_t place = 0;
    if (!text_or_null(tok, &text)) return false;
    cut = d1_text_cut(text, text_max[field]);
    for (; place < cut.len; place++) room[place] = cut.ptr[place];
    row->text_len[field] = place;
    return true;
}

bool d1_row_name_decode(d1_row *row, const jpull_tok_t *tok) {
    core_str_t text, trimmed, cut;
    if (!text_or_null(tok, &text)) return false;
    trimmed = core_str_trim(text);
    cut = d1_text_cut(trimmed, D1_ROW_NAME_MAX);
    if (cut.len > 0) memcpy(row->name, cut.ptr, cut.len);
    row->name_len = d1_row_small(cut.len);
    row->slug_len = d1_row_small(d1_text_slug_body(trimmed, row->slug_body, &row->slug_fits));
    return true;
}
