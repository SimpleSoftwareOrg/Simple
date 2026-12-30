#include <string.h>

#include "lib/base/core/units.h"
#include "systems/posting/editorial/text_rules/src/text_rules_internal.h"

enum {
    TEXT_RULES_SMALL_NUM_DIGITS = 4,
    TEXT_RULES_HOUR_DIGITS_MAX = 2,
    TEXT_RULES_MINUTE_DIGITS = 2,
    TEXT_RULES_MINUTE_LAST = 59,
    TEXT_RULES_AGE_DIGITS_MAX = 3,
    TEXT_RULES_SMALL_CHE = 0x0447
};

typedef struct text_rules_phrase {
    const char *first;
    const char *second;
    const char *third;
} text_rules_phrase;

static const text_rules_phrase TEXT_RULES_FREE_PHRASES[] = {
    {"free", "entry", NULL},
    {"free", "entrance", NULL},
    {"\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4", "\xD1\x81\xD0\xB2\xD0\xBE\xD0\xB1\xD0\xBE\xD0\xB4\xD0\xB5\xD0\xBD", NULL},
    {"\xD1\x81\xD0\xB2\xD0\xBE\xD0\xB1\xD0\xBE\xD0\xB4\xD0\xB5\xD0\xBD", "\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4", NULL},
    {"\xD0\xB1\xD0\xB5\xD0\xB7\xD0\xBF\xD0\xBB\xD0\xB0\xD1\x82\xD0\xB5\xD0\xBD", "\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4", NULL},
    {"\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4\xD1\x8A\xD1\x82", "\xD0\xB5",
     "\xD1\x81\xD0\xB2\xD0\xBE\xD0\xB1\xD0\xBE\xD0\xB4\xD0\xB5\xD0\xBD"},
    {"\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4\xD1\x8A\xD1\x82", "\xD0\xB5",
     "\xD0\xB1\xD0\xB5\xD0\xB7\xD0\xBF\xD0\xBB\xD0\xB0\xD1\x82\xD0\xB5\xD0\xBD"}};

static bool text_rules_match_cstr(text_rules_cursor *cursor, size_t offset, const char *word, size_t *out_end) {
    text_rules_span span = {.bytes = (const uint8_t *)word, .length = strlen(word)};
    return text_rules_match_folded_word(cursor, offset, span, out_end);
}

static bool text_rules_next_phrase_word(text_rules_cursor *cursor, size_t prev_end, const char *word,
                                        size_t *out_end) {
    bool sep_valid = false;
    size_t word_start = text_rules_skip_sep(cursor, prev_end, &sep_valid);
    if (!sep_valid) {
        return false;
    }
    return text_rules_match_cstr(cursor, word_start, word, out_end);
}

static bool text_rules_phrase_matches(text_rules_cursor *cursor, size_t offset, const text_rules_phrase *phrase,
                                      size_t *out_end) {
    size_t pos = 0;
    if (!text_rules_match_cstr(cursor, offset, phrase->first, &pos)) {
        return false;
    }
    if (!text_rules_next_phrase_word(cursor, pos, phrase->second, &pos)) {
        return false;
    }
    if (phrase->third != NULL && !text_rules_next_phrase_word(cursor, pos, phrase->third, &pos)) {
        return false;
    }
    if (!text_rules_right_boundary_ok(cursor->text, pos)) {
        return false;
    }
    *out_end = pos;
    return true;
}

bool text_rules_free_phrase_at(text_rules_cursor *cursor, size_t offset, text_rules_place *out_place) {
    size_t count = sizeof TEXT_RULES_FREE_PHRASES / sizeof TEXT_RULES_FREE_PHRASES[0];
    if (!text_rules_left_boundary_ok(cursor->text, offset)) {
        return false;
    }
    for (size_t idx = 0; idx < count; idx++) {
        size_t end = 0;
        if (text_rules_phrase_matches(cursor, offset, &TEXT_RULES_FREE_PHRASES[idx], &end)) {
            *out_place = (text_rules_place){offset, end - offset};
            return true;
        }
    }
    return false;
}

static bool text_rules_is_digit_cp(uint32_t point) {
    return point >= '0' && point <= '9';
}

size_t text_rules_read_small_num(text_rules_cursor *cursor, size_t offset, size_t *digits, uint32_t *value) {
    size_t pos = offset;
    uint32_t acc = 0;
    *digits = 0;
    while (pos < cursor->text.length) {
        size_t next_pos = *digits > 0 ? text_rules_skip_soft(cursor, pos) : pos;
        text_rules_sign sign = {0};
        text_rules_step(cursor);
        if (!text_rules_sign_at(cursor->text, next_pos, &sign) || !text_rules_is_digit_cp(sign.codepoint)) {
            break;
        }
        if (*digits < TEXT_RULES_SMALL_NUM_DIGITS) {
            acc = acc * CORE_DECIMAL_BASE + (sign.codepoint - '0');
        }
        *digits += 1u;
        pos = next_pos + 1u;
    }
    *value = acc;
    return pos;
}

static bool text_rules_match_hour_suffix(text_rules_cursor *cursor, size_t offset, size_t *out_end) {
    size_t pos = text_rules_skip_horiz(cursor, offset);
    text_rules_sign sign = {0};
    size_t end = 0;
    if (!text_rules_sign_at(cursor->text, pos, &sign) ||
        (text_rules_fold_cp(sign.codepoint) != 'h' && text_rules_fold_cp(sign.codepoint) != TEXT_RULES_SMALL_CHE)) {
        return false;
    }
    end = pos + sign.width;
    if (end < cursor->text.length && cursor->text.bytes[end] == '.' &&
        text_rules_right_boundary_ok(cursor->text, end + 1u)) {
        *out_end = end + 1u;
        return true;
    }
    if (!text_rules_right_boundary_ok(cursor->text, end)) {
        return false;
    }
    *out_end = end;
    return true;
}

static size_t text_rules_exempt_clock_tail(text_rules_cursor *cursor, size_t sep_pos, uint32_t first_val) {
    size_t min_len = 0;
    uint32_t min_val = 0;
    size_t min_end = text_rules_read_small_num(cursor, sep_pos + 1u, &min_len, &min_val);
    size_t suf_end = 0;
    if (min_len != TEXT_RULES_MINUTE_DIGITS || min_val > TEXT_RULES_MINUTE_LAST || (first_val == CORE_HOURS_PER_DAY && min_val != 0u)) {
        return 0;
    }
    if (cursor->text.bytes[sep_pos] == ':') {
        return text_rules_match_hour_suffix(cursor, min_end, &suf_end) ? suf_end : min_end;
    }
    return text_rules_match_hour_suffix(cursor, min_end, &suf_end) ? suf_end : 0;
}

static size_t text_rules_exempt_clock(text_rules_cursor *cursor, size_t after_first, size_t first_len,
                                      uint32_t first_val) {
    size_t sep_pos = text_rules_skip_soft(cursor, after_first);
    size_t suf_end = 0;
    if (first_len == 0 || first_len > TEXT_RULES_HOUR_DIGITS_MAX || first_val > CORE_HOURS_PER_DAY) {
        return 0;
    }
    if (sep_pos < cursor->text.length &&
        (cursor->text.bytes[sep_pos] == ':' || cursor->text.bytes[sep_pos] == '.')) {
        size_t tail_end = text_rules_exempt_clock_tail(cursor, sep_pos, first_val);
        if (tail_end != 0) {
            return tail_end;
        }
    }
    return text_rules_match_hour_suffix(cursor, after_first, &suf_end) ? suf_end : 0;
}

static size_t text_rules_exempt_year(text_rules_cursor *cursor, size_t month_end) {
    size_t dot_pos = text_rules_skip_soft(cursor, month_end);
    size_t year_len = 0;
    uint32_t year_val = 0;
    size_t year_end = 0;
    if (dot_pos >= cursor->text.length || cursor->text.bytes[dot_pos] != '.') {
        return month_end;
    }
    year_end = text_rules_read_small_num(cursor, dot_pos + 1u, &year_len, &year_val);
    if (year_len == TEXT_RULES_SHORT_YEAR_DIGITS || year_len == TEXT_RULES_YEAR_DIGITS) {
        return year_end;
    }
    return month_end;
}

static size_t text_rules_exempt_month(text_rules_cursor *cursor, size_t dot_pos) {
    size_t month_len = 0;
    uint32_t month_val = 0;
    size_t month_end = text_rules_read_small_num(cursor, dot_pos + 1u, &month_len, &month_val);
    if (month_len == 0 || month_len > TEXT_RULES_MONTH_DIGITS_MAX || month_val < 1u || month_val > TEXT_RULES_MONTH_LAST) {
        return 0;
    }
    return text_rules_exempt_year(cursor, month_end);
}

static size_t text_rules_exempt_date(text_rules_cursor *cursor, size_t after_first, size_t first_len,
                                     uint32_t first_val) {
    size_t dot_pos = text_rules_skip_soft(cursor, after_first);
    if (first_len == 0 || first_len > TEXT_RULES_DAY_DIGITS_MAX || first_val < 1u || first_val > TEXT_RULES_DAY_LAST) {
        return 0;
    }
    if (dot_pos >= cursor->text.length || cursor->text.bytes[dot_pos] != '.') {
        return 0;
    }
    return text_rules_exempt_month(cursor, dot_pos);
}

static size_t text_rules_exempt_age(text_rules_cursor *cursor, size_t after_first, size_t first_len) {
    size_t plus_pos = text_rules_skip_soft(cursor, after_first);
    if (first_len == 0 || first_len > TEXT_RULES_AGE_DIGITS_MAX || plus_pos >= cursor->text.length) {
        return 0;
    }
    return cursor->text.bytes[plus_pos] == '+' ? (plus_pos + 1u) : 0;
}

static size_t text_rules_entry_label_end(text_rules_cursor *cursor, size_t label_start) {
    static const char label_en[] = "entry";
    static const char label_bg[] = "\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4";
    size_t word_end = 0;
    size_t colon_pos = 0;
    if (!text_rules_match_cstr(cursor, label_start, label_en, &word_end) &&
        !text_rules_match_cstr(cursor, label_start, label_bg, &word_end)) {
        return 0;
    }
    colon_pos = text_rules_skip_horiz(cursor, word_end);
    if (colon_pos >= cursor->text.length || cursor->text.bytes[colon_pos] != ':') {
        return 0;
    }
    return colon_pos + 1u;
}

static size_t text_rules_entry_exempt(text_rules_cursor *cursor, size_t after_first, size_t first_len,
                                      uint32_t first_val) {
    size_t exempt = text_rules_exempt_clock(cursor, after_first, first_len, first_val);
    if (exempt == 0) {
        exempt = text_rules_exempt_date(cursor, after_first, first_len, first_val);
    }
    if (exempt == 0) {
        exempt = text_rules_exempt_day_month(cursor, after_first, first_len, first_val);
    }
    if (exempt == 0) {
        exempt = text_rules_exempt_age(cursor, after_first, first_len);
    }
    return exempt;
}

static size_t text_rules_entry_check_num(text_rules_cursor *cursor, size_t num_pos, bool *is_price) {
    size_t first_len = 0;
    uint32_t first_val = 0;
    size_t after_first = text_rules_read_small_num(cursor, num_pos, &first_len, &first_val);
    size_t exempt = text_rules_entry_exempt(cursor, after_first, first_len, first_val);
    text_rules_num_res full = {0};
    if (exempt != 0) {
        *is_price = false;
        return exempt;
    }
    full = text_rules_match_number(cursor, num_pos);
    *is_price = full.ok_price;
    return full.run_end;
}

static size_t text_rules_entry_skip_non_digit(text_rules_cursor *cursor, size_t pos, text_rules_sign sign) {
    size_t end = text_rules_is_word_cp(sign.codepoint) ? text_rules_exempt_month_day(cursor, pos) : 0;
    return end > pos ? end : (pos + sign.width);
}

static bool text_rules_entry_handle_digit(text_rules_cursor *cursor, size_t *pos, size_t *found_end) {
    bool is_price = false;
    size_t end = text_rules_entry_check_num(cursor, *pos, &is_price);
    if (is_price) {
        *found_end = end;
        return false;
    }
    *pos = end;
    return true;
}

static bool text_rules_entry_step(text_rules_cursor *cursor, size_t *pos, size_t *found_end) {
    text_rules_sign sign = {0};
    text_rules_step(cursor);
    if (!text_rules_sign_at(cursor->text, *pos, &sign) || sign.kind == TEXT_RULES_SIGN_LINE_BREAK) {
        return false;
    }
    if (!text_rules_left_boundary_ok(cursor->text, *pos)) {
        *pos += sign.width;
        return true;
    }
    if (!text_rules_is_digit_cp(sign.codepoint)) {
        *pos = text_rules_entry_skip_non_digit(cursor, *pos, sign);
        return true;
    }
    return text_rules_entry_handle_digit(cursor, pos, found_end);
}

static size_t text_rules_entry_find_price(text_rules_cursor *cursor, size_t after_colon) {
    size_t pos = after_colon;
    size_t found_end = 0;
    bool running = true;
    while (pos < cursor->text.length && running) {
        running = text_rules_entry_step(cursor, &pos, &found_end);
    }
    return found_end;
}

bool text_rules_entry_line_at(text_rules_cursor *cursor, size_t offset, text_rules_place *out_place) {
    size_t label_start = text_rules_skip_horiz(cursor, offset);
    size_t after_colon = text_rules_entry_label_end(cursor, label_start);
    size_t end = 0;
    if (after_colon == 0) {
        return false;
    }
    end = text_rules_entry_find_price(cursor, after_colon);
    if (end == 0) {
        return false;
    }
    *out_place = (text_rules_place){label_start, end - label_start};
    return true;
}
