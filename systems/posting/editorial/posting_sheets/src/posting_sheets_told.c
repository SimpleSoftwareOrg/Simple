#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

enum { TOLD_NUMBER_LEAST = 9 };

static bool is_digit(char sign) {
    return sign >= '0' && sign <= '9';
}

static bool is_letter(char sign) {
    return (sign >= 'a' && sign <= 'z') || (sign >= 'A' && sign <= 'Z');
}

static bool is_mail_sign(core_str_t text, size_t pos) {
    const char before = pos > 0u ? text.ptr[pos - 1u] : ' ';
    return text.ptr[pos] == '@' && (is_digit(before) || is_letter(before));
}

static size_t number_end(core_str_t text, size_t start) {
    size_t end = start;
    while (end < text.len && is_digit(text.ptr[end])) end += 1u;
    return end;
}

static bool holds_what_no_page_shows(core_str_t text) {
    for (size_t pos = 0u; pos < text.len; pos++) {
        const size_t end = number_end(text, pos);
        if (is_mail_sign(text, pos)) return true;
        if (end == pos) continue;
        if (end - pos >= TOLD_NUMBER_LEAST && (pos == 0u || !is_letter(text.ptr[pos - 1u])) && (end == text.len || !is_letter(text.ptr[end]))) return true;
        pos = end - 1u;
    }
    return false;
}

core_str_t posting_sheets_told(core_str_t text, uint8_t state) {
    if (text.ptr == NULL || !holds_what_no_page_shows(text)) return text;
    if (state == POSTING_COLUMNS_STATE_NOT_SENT) return core_str_from_cstr("Refused by the channel. Ask Claude what the channel answered.");
    return core_str_from_cstr("A long number or a mail address stands here, which this page does not show. Ask Claude for these words.");
}
