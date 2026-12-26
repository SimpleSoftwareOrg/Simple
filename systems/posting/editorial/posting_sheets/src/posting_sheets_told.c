#include <string.h>

#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

enum { TOLD_NUMBER_LEAST = 9, TOLD_OWN_NUMBER = 32, TOLD_SENTENCE_BYTES = 400 };

static bool is_between(char sign, char first, char last) {
    const unsigned char code = (unsigned char)sign;
    return code >= (unsigned char)first && code <= (unsigned char)last;
}

static bool is_digit(char sign) {
    return is_between(sign, '0', '9');
}

static bool is_letter(char sign) {
    return is_between(sign, 'a', 'z') || is_between(sign, 'A', 'Z');
}

static bool is_mail_sign(core_str_t text, size_t pos) {
    if (pos == 0u || text.ptr[pos] != '@') return false;
    return is_digit(text.ptr[pos - 1u]) || is_letter(text.ptr[pos - 1u]);
}

static size_t number_end(core_str_t text, size_t start) {
    size_t end = start;
    while (end < text.len && is_digit(text.ptr[end])) end += 1u;
    return end;
}

static bool is_hex(char sign) {
    return is_digit(sign) || is_between(sign, 'a', 'f');
}

static bool is_in_word(core_str_t text, size_t pos) {
    return pos < text.len && (is_digit(text.ptr[pos]) || is_letter(text.ptr[pos]));
}

static bool is_own_number(core_str_t text, size_t pos) {
    size_t start = pos;
    size_t end;
    while (start > 0u && is_in_word(text, start - 1u)) start -= 1u;
    end = start;
    while (is_in_word(text, end) && is_hex(text.ptr[end])) end += 1u;
    return end - start == TOLD_OWN_NUMBER && !is_in_word(text, end);
}

static bool is_phone_number(core_str_t text, size_t pos) {
    uint32_t digits = 0u;
    if (text.ptr[pos] != '+') return false;
    for (size_t next = pos + 1u; next < text.len && (is_digit(text.ptr[next]) || strchr(" -()./", text.ptr[next]) != NULL); next++) {
        digits += is_digit(text.ptr[next]) ? 1u : 0u;
    }
    return digits >= TOLD_NUMBER_LEAST;
}

static bool holds_what_no_page_shows(core_str_t text) {
    for (size_t pos = 0u; pos < text.len; pos++) {
        const size_t end = number_end(text, pos);
        if (is_mail_sign(text, pos) || is_phone_number(text, pos)) return true;
        if (end == pos) continue;
        if (end - pos >= TOLD_NUMBER_LEAST && !is_own_number(text, pos)) return true;
        pos = end - 1u;
    }
    return false;
}

core_str_t posting_sheets_told(core_str_t text, uint8_t state) {
    if (text.ptr == NULL || !holds_what_no_page_shows(text)) return text;
    if (state == POSTING_COLUMNS_STATE_NOT_SENT) return core_str_from_cstr("Refused by the channel. Ask Claude what the channel answered.");
    return core_str_from_cstr("A long number or a mail address stands here, which this page does not show. Ask Claude for these words.");
}

core_str_t posting_sheets_says(core_str_t text, uint8_t state) {
    if (text.ptr == NULL || memchr(text.ptr, ' ', text.len) == NULL) return (core_str_t){0};
    return posting_sheets_told(text, state);
}

static bool needs_nobody(const posting_columns_item *item) {
    if (item->state == POSTING_COLUMNS_STATE_PLANNED) return item->leaves_words.len > 0u;
    return item->state == POSTING_COLUMNS_STATE_POSTED || item->state == POSTING_COLUMNS_STATE_SENDING ||
           item->state == POSTING_COLUMNS_STATE_TAKEN_BACK;
}

core_str_t posting_sheets_or_ask(core_str_t told, const posting_columns_item *item) {
    if (told.len > 0u || item->needs.len > 0u || item->step.len > 0u || needs_nobody(item)) return told;
    return core_str_from_cstr("Ask Claude what to do with this post.");
}

static char capital_of(char sign) {
    static const char capitals[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    return capitals[(size_t)((unsigned char)sign - (unsigned char)'a')];
}

void posting_sheets_put_sentence(rows *builder, uint8_t key, core_str_t text) {
    char room[TOLD_SENTENCE_BYTES];
    if (text.ptr == NULL || text.len == 0u) return;
    if (!is_between(text.ptr[0], 'a', 'z') || text.len > sizeof room) {
        rows_text(builder, key, text);
        return;
    }
    memcpy(room, text.ptr, text.len);
    room[0] = capital_of(text.ptr[0]);
    rows_text(builder, key, (core_str_t){room, text.len});
}
