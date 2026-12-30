#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

enum { TOLD_NUMBER_LEAST = 9, TOLD_OWN_NUMBER = 32, TOLD_WORD_LEAST = 24, TOLD_WIDE_DIGIT = 3, TOLD_SENTENCE_BYTES = 400 };

static bool is_between(char sign, char first, char last) {
    const unsigned char code = (unsigned char)sign;
    return code >= (unsigned char)first && code <= (unsigned char)last;
}

static bool is_digit(char sign) {
    return is_between(sign, '0', '9');
}

static bool is_in_word(core_str_t text, size_t pos) {
    return pos < text.len && (is_digit(text.ptr[pos]) || is_between(text.ptr[pos], 'a', 'z') || is_between(text.ptr[pos], 'A', 'Z'));
}

static bool is_blank(core_str_t text, size_t pos) {
    return pos >= text.len || (unsigned char)text.ptr[pos] <= (unsigned char)' ';
}

static core_str_t rest_of(core_str_t text, size_t pos) {
    return (core_str_t){text.ptr + pos, text.len - pos};
}

static size_t own_number(core_str_t text, size_t pos) {
    size_t end = pos;
    if (pos > 0u && is_in_word(text, pos - 1u)) return 0u;
    while (end < text.len && (is_digit(text.ptr[end]) || is_between(text.ptr[end], 'a', 'f'))) end += 1u;
    return end - pos == TOLD_OWN_NUMBER && !is_in_word(text, end) ? TOLD_OWN_NUMBER : 0u;
}

static bool has_form(core_str_t text, size_t pos, const char *form) {
    const size_t bytes = strlen(form);
    if (text.len - pos < bytes) return false;
    for (size_t index = 0u; index < bytes; index++) {
        const char sign = text.ptr[pos + index];
        if (form[index] == '0' ? !is_digit(sign) : sign != form[index]) return false;
    }
    return true;
}

enum { TOLD_MONTH_AT = sizeof "2000-" - 1u, TOLD_DAY_AT = sizeof "2000-00-" - 1u };

static size_t own_date(core_str_t text, size_t pos) {
    static const char form[] = "2000-00-00 00:00";
    size_t bytes = sizeof form - 1u;
    if (pos > 0u && !is_blank(text, pos - 1u) && text.ptr[pos - 1u] != '"') return 0u;
    if (!has_form(text, pos, form)) return 0u;
    if (pos + bytes < text.len && text.ptr[pos + bytes] == 'Z') bytes += 1u;
    if (is_in_word(text, pos + bytes)) return 0u;
    return is_between(text.ptr[pos + TOLD_MONTH_AT], '0', '1') && is_between(text.ptr[pos + TOLD_DAY_AT], '0', '3') ? bytes : 0u;
}

static size_t digit_bytes(core_str_t text, size_t pos) {
    static const char wide[] = "\uff10";
    static const char last[] = "\uff19";
    const core_str_t left = rest_of(text, pos);
    if (left.len > 0u && is_digit(left.ptr[0])) return 1u;
    if (left.len < TOLD_WIDE_DIGIT || memcmp(left.ptr, wide, TOLD_WIDE_DIGIT - 1u) != 0) return 0u;
    return is_between(left.ptr[TOLD_WIDE_DIGIT - 1u], wide[TOLD_WIDE_DIGIT - 1u], last[TOLD_WIDE_DIGIT - 1u]) ? TOLD_WIDE_DIGIT : 0u;
}

static bool is_long_number(core_str_t text, size_t pos) {
    size_t digits = 0u;
    size_t next = pos;
    if (digit_bytes(text, pos) == 0u) return false;
    while (next < text.len && digits < TOLD_NUMBER_LEAST) {
        const size_t bytes = digit_bytes(text, next);
        if (bytes == 0u && strchr(" -()./", text.ptr[next]) == NULL) return false;
        digits += bytes > 0u ? 1u : 0u;
        next += bytes > 0u ? bytes : 1u;
    }
    return digits >= TOLD_NUMBER_LEAST;
}

static bool is_mail_sign(core_str_t text, size_t pos) {
    return text.ptr[pos] == '@' && pos > 0u && !is_blank(text, pos - 1u);
}

static bool is_plain_address(core_str_t word) {
    return core_str_starts_with(word, core_str_from_cstr("https://")) && core_str_find(word, core_str_from_cstr("?")) == CORE_NPOS;
}

static bool is_long_word(core_str_t text, size_t pos) {
    size_t signs = 0u;
    size_t end = pos;
    if (pos > 0u && !is_blank(text, pos - 1u)) return false;
    while (!is_blank(text, end)) {
        const size_t own = own_number(text, end);
        if (own == 0u && !json_utf8_continues((unsigned char)text.ptr[end])) signs += 1u;
        end += own > 0u ? own : 1u;
    }
    return signs >= TOLD_WORD_LEAST && !is_plain_address((core_str_t){text.ptr + pos, end - pos});
}

static bool holds_what_no_page_shows(core_str_t text) {
    size_t pos = 0u;
    while (pos < text.len) {
        const size_t own = own_number(text, pos) + own_date(text, pos);
        if (is_long_word(text, pos)) return true;
        if (own == 0u && (is_mail_sign(text, pos) || is_long_number(text, pos))) return true;
        pos += own > 0u ? own : 1u;
    }
    return false;
}

core_str_t posting_sheets_told(core_str_t text, uint8_t state) {
    if (text.ptr == NULL || !holds_what_no_page_shows(text)) return text;
    if (state == POSTING_COLUMNS_STATE_NOT_SENT) return core_str_from_cstr("Refused by the channel. Ask Claude what the channel answered.");
    return core_str_from_cstr("A long number, a key or an address stands here, which this page does not show. Ask Claude for these words.");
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
