#include <string.h>

#include "systems/posting/editorial/text_rules/src/text_rules_internal.h"

enum { TEXT_RULES_GROUP_DIGITS = 3, TEXT_RULES_EN_DASH = 0x2013, TEXT_RULES_EM_DASH = 0x2014 };

typedef struct text_rules_currency {
    const char *word;
    bool is_symbol;
    bool need_blank_after;
    bool allow_dot;
} text_rules_currency;

static const text_rules_currency TEXT_RULES_CURRENCIES[] = {
    {"\xE2\x82\xAC", true, false, false},
    {"$", true, false, false},
    {"\xC2\xA3", true, false, false},
    {"euros", false, true, false},
    {"euro", false, true, false},
    {"eur", false, false, false},
    {"usd", false, false, false},
    {"gbp", false, false, false},
    {"bgn", false, false, false},
    {"dollars", false, true, false},
    {"dollar", false, true, false},
    {"\xD0\xB5\xD0\xB2\xD1\x80\xD0\xBE", false, true, false},
    {"\xD0\xB5\xD0\xB2\xD1\x80\xD0\xB0", false, true, false},
    {"\xD0\xB4\xD0\xBE\xD0\xBB\xD0\xB0\xD1\x80\xD0\xB0", false, true, false},
    {"\xD0\xB4\xD0\xBE\xD0\xBB\xD0\xB0\xD1\x80", false, true, false},
    {"\xD0\xBB\xD0\xB5\xD0\xB2\xD0\xB0", false, true, false},
    {"\xD0\xBB\xD0\xB5\xD0\xB2", false, true, false},
    {"lv", false, false, true},
    {"\xD0\xBB\xD0\xB2", false, false, true}};

static size_t text_rules_skip_unseen_only(text_rules_cursor *cursor, size_t offset) {
    size_t pos = offset;
    while (pos < cursor->text.length) {
        text_rules_sign sign = {0};
        text_rules_step(cursor);
        if (!text_rules_sign_at(cursor->text, pos, &sign) || sign.kind != TEXT_RULES_SIGN_UNSEEN) {
            break;
        }
        pos += sign.width;
    }
    return pos;
}

static size_t text_rules_digits_run(text_rules_cursor *cursor, size_t offset, size_t *digits) {
    size_t pos = offset;
    while (pos < cursor->text.length) {
        size_t next_pos = pos;
        if (*digits > 0) {
            next_pos = text_rules_skip_unseen_only(cursor, pos);
        }
        text_rules_step(cursor);
        if (next_pos >= cursor->text.length || !text_rules_is_ascii_digit(cursor->text.bytes[next_pos])) {
            break;
        }
        *digits += 1u;
        pos = next_pos + 1u;
    }
    return pos;
}

static size_t text_rules_one_blank_no_break(text_rules_cursor *cursor, size_t offset) {
    text_rules_sign sign = {0};
    if (!text_rules_sign_at(cursor->text, offset, &sign)) {
        return offset;
    }
    if (sign.kind == TEXT_RULES_SIGN_HARD_SPACE || sign.kind == TEXT_RULES_SIGN_SOFT_SPACE) {
        return offset + sign.width;
    }
    return offset;
}

static size_t text_rules_try_group(text_rules_cursor *cursor, size_t pos, size_t *digits) {
    size_t after_blank = text_rules_one_blank_no_break(cursor, pos);
    size_t group_digits = 0;
    size_t group_end = 0;
    if (after_blank == pos) {
        return pos;
    }
    group_end = text_rules_digits_run(cursor, after_blank, &group_digits);
    if (group_digits != TEXT_RULES_GROUP_DIGITS) {
        return pos;
    }
    *digits += TEXT_RULES_GROUP_DIGITS;
    return group_end;
}

static size_t text_rules_try_decimal(text_rules_cursor *cursor, size_t pos, size_t *digits) {
    size_t sep_pos = text_rules_skip_unseen_only(cursor, pos);
    size_t frac_digits = 0;
    size_t frac_end = 0;
    if (sep_pos >= cursor->text.length) {
        return pos;
    }
    if (cursor->text.bytes[sep_pos] != '.' && cursor->text.bytes[sep_pos] != ',') {
        return pos;
    }
    frac_end = text_rules_digits_run(cursor, sep_pos + 1u, &frac_digits);
    if (frac_digits == 0) {
        return pos;
    }
    *digits += frac_digits;
    return frac_end;
}

static size_t text_rules_try_dash_tail(text_rules_cursor *cursor, size_t pos) {
    size_t sep_pos = text_rules_skip_unseen_only(cursor, pos);
    size_t dash_pos = 0;
    text_rules_sign sign = {0};
    if (sep_pos >= cursor->text.length) {
        return pos;
    }
    if (cursor->text.bytes[sep_pos] != '.' && cursor->text.bytes[sep_pos] != ',') {
        return pos;
    }
    dash_pos = text_rules_skip_unseen_only(cursor, sep_pos + 1u);
    if (!text_rules_sign_at(cursor->text, dash_pos, &sign)) {
        return pos;
    }
    if (sign.codepoint != '-' && sign.codepoint != TEXT_RULES_EN_DASH) {
        return pos;
    }
    return dash_pos + sign.width;
}

static size_t text_rules_try_groups(text_rules_cursor *cursor, size_t pos, size_t *digits) {
    size_t next_pos = text_rules_try_group(cursor, pos, digits);
    while (next_pos > pos) {
        pos = next_pos;
        next_pos = text_rules_try_group(cursor, pos, digits);
    }
    return pos;
}

text_rules_num_res text_rules_match_number(text_rules_cursor *cursor, size_t offset) {
    text_rules_num_res result = {0};
    size_t pos = text_rules_digits_run(cursor, offset, &result.digits);
    size_t dec_pos = 0;
    if (result.digits == 0) {
        return result;
    }
    if (result.digits <= TEXT_RULES_GROUP_DIGITS) {
        pos = text_rules_try_groups(cursor, pos, &result.digits);
    }
    dec_pos = text_rules_try_decimal(cursor, pos, &result.digits);
    pos = dec_pos > pos ? dec_pos : text_rules_try_dash_tail(cursor, pos);
    result.end = pos;
    result.run_end = pos;
    result.ok_price = result.digits <= TEXT_RULES_PRICE_DIGITS_MAX;
    return result;
}

static size_t text_rules_match_one_currency(text_rules_cursor *cursor, size_t offset,
                                            const text_rules_currency *item, bool check_right) {
    text_rules_span word = {.bytes = (const uint8_t *)item->word, .length = strlen(item->word)};
    size_t end = 0;
    if (!text_rules_match_folded_word(cursor, offset, word, &end)) {
        return 0;
    }
    if (item->allow_dot && end < cursor->text.length && cursor->text.bytes[end] == '.') {
        if (!check_right || text_rules_right_boundary_ok(cursor->text, end + 1u)) {
            return end + 1u;
        }
    }
    if (check_right && !item->is_symbol && !text_rules_right_boundary_ok(cursor->text, end)) {
        return 0;
    }
    return end;
}

static bool text_rules_cur_lead_ok(uint32_t folded_lead, const char *word) {
    uint32_t first = 0;
    text_rules_span span = {.bytes = (const uint8_t *)word, .length = strlen(word)};
    if (text_rules_utf8_next(span, 0, &first) == 0) {
        return false;
    }
    return text_rules_fold_cp(first) == folded_lead;
}

static bool text_rules_lead_folded(text_rules_cursor *cursor, size_t offset, uint32_t *folded) {
    text_rules_sign lead = {0};
    if (!text_rules_sign_at(cursor->text, offset, &lead)) {
        return false;
    }
    *folded = text_rules_fold_cp(lead.codepoint);
    return true;
}

size_t text_rules_match_currency_at(text_rules_cursor *cursor, size_t offset, bool *is_symbol) {
    size_t count = sizeof TEXT_RULES_CURRENCIES / sizeof TEXT_RULES_CURRENCIES[0];
    uint32_t folded = 0;
    if (!text_rules_lead_folded(cursor, offset, &folded)) {
        return 0;
    }
    for (size_t idx = 0; idx < count; idx++) {
        const text_rules_currency *item = &TEXT_RULES_CURRENCIES[idx];
        size_t end = text_rules_cur_lead_ok(folded, item->word)
                         ? text_rules_match_one_currency(cursor, offset, item, true)
                         : 0;
        if (end != 0) {
            *is_symbol = item->is_symbol;
            return end;
        }
    }
    return 0;
}

static size_t text_rules_match_range_word(text_rules_cursor *cursor, size_t pos) {
    static const char word_or[] = "or";
    static const char word_ili[] = "\xD0\xB8\xD0\xBB\xD0\xB8";
    text_rules_span span_or = {.bytes = (const uint8_t *)word_or, .length = sizeof word_or - 1u};
    text_rules_span span_ili = {.bytes = (const uint8_t *)word_ili, .length = sizeof word_ili - 1u};
    size_t end = 0;
    if (!text_rules_match_folded_word(cursor, pos, span_or, &end) &&
        !text_rules_match_folded_word(cursor, pos, span_ili, &end)) {
        return 0;
    }
    return text_rules_right_boundary_ok(cursor->text, end) ? end : 0;
}

static size_t text_rules_match_range_punct(text_rules_cursor *cursor, size_t pos) {
    text_rules_sign sign = {0};
    if (!text_rules_sign_at(cursor->text, pos, &sign)) {
        return 0;
    }
    if (sign.codepoint == '-' || sign.codepoint == '/' || sign.codepoint == TEXT_RULES_EN_DASH || sign.codepoint == TEXT_RULES_EM_DASH) {
        return pos + sign.width;
    }
    if (sign.codepoint == ',' && text_rules_skip_horiz(cursor, pos + 1u) > pos + 1u) {
        return pos + 1u;
    }
    return 0;
}

static size_t text_rules_match_range_sep(text_rules_cursor *cursor, size_t offset) {
    size_t pos = text_rules_skip_horiz(cursor, offset);
    size_t sep_end = text_rules_match_range_punct(cursor, pos);
    if (sep_end != 0) {
        return text_rules_skip_horiz(cursor, sep_end);
    }
    if (pos == offset) {
        return 0;
    }
    sep_end = text_rules_match_range_word(cursor, pos);
    if (sep_end == 0) {
        return 0;
    }
    pos = text_rules_skip_horiz(cursor, sep_end);
    return pos > sep_end ? pos : 0;
}

static size_t text_rules_extend_range(text_rules_cursor *cursor, size_t end) {
    size_t cur_end = end;
    while (cur_end < cursor->text.length) {
        size_t next_start = text_rules_match_range_sep(cursor, cur_end);
        text_rules_num_res next_num = {0};
        if (next_start == 0) {
            break;
        }
        next_num = text_rules_match_number(cursor, next_start);
        if (!next_num.ok_price) {
            break;
        }
        cur_end = next_num.end;
    }
    return cur_end;
}

static size_t text_rules_currency_after_num(text_rules_cursor *cursor, size_t chain_end) {
    bool sep_valid = false;
    bool is_symbol = false;
    size_t cur_start = text_rules_skip_sep(cursor, chain_end, &sep_valid);
    if (!sep_valid) {
        return 0;
    }
    return text_rules_match_currency_at(cursor, cur_start, &is_symbol);
}

static bool text_rules_price_num_first(text_rules_cursor *cursor, size_t offset, text_rules_place *out_place,
                                       size_t *skip_to) {
    text_rules_num_res first = text_rules_match_number(cursor, offset);
    size_t chain_end = 0;
    size_t cur_end = 0;
    if (first.digits == 0) {
        return false;
    }
    if (!first.ok_price) {
        *skip_to = first.run_end;
        return false;
    }
    chain_end = text_rules_extend_range(cursor, first.end);
    cur_end = text_rules_currency_after_num(cursor, chain_end);
    if (cur_end == 0) {
        *skip_to = chain_end;
        return false;
    }
    *out_place = (text_rules_place){offset, cur_end - offset};
    return true;
}

static bool text_rules_cur_number_follows(text_rules_cursor *cursor, size_t cur_end,
                                          const text_rules_currency *item, size_t *out_end) {
    bool sep_valid = false;
    size_t num_start = text_rules_skip_sep(cursor, cur_end, &sep_valid);
    text_rules_num_res num = {0};
    if (!sep_valid || (item->need_blank_after && num_start == cur_end)) {
        return false;
    }
    num = text_rules_match_number(cursor, num_start);
    if (!num.ok_price || (!item->is_symbol && !text_rules_right_boundary_ok(cursor->text, num.end))) {
        return false;
    }
    *out_end = text_rules_extend_range(cursor, num.end);
    return true;
}

static bool text_rules_try_cur_first(text_rules_cursor *cursor, size_t offset, const text_rules_currency *item,
                                     text_rules_place *out_place) {
    size_t cur_end = text_rules_match_one_currency(cursor, offset, item, false);
    size_t num_end = 0;
    if (cur_end != 0 && text_rules_cur_number_follows(cursor, cur_end, item, &num_end)) {
        *out_place = (text_rules_place){offset, num_end - offset};
        return true;
    }
    return false;
}

static bool text_rules_price_cur_first(text_rules_cursor *cursor, size_t offset, text_rules_place *out_place) {
    bool left_ok = text_rules_left_boundary_ok(cursor->text, offset);
    size_t count = sizeof TEXT_RULES_CURRENCIES / sizeof TEXT_RULES_CURRENCIES[0];
    uint32_t folded = 0;
    if (!text_rules_lead_folded(cursor, offset, &folded)) {
        return false;
    }
    for (size_t idx = 0; idx < count; idx++) {
        const text_rules_currency *item = &TEXT_RULES_CURRENCIES[idx];
        if ((!item->is_symbol && !left_ok) || !text_rules_cur_lead_ok(folded, item->word)) {
            continue;
        }
        if (text_rules_try_cur_first(cursor, offset, item, out_place)) {
            return true;
        }
    }
    return false;
}

typedef struct text_rules_price_step_state {
    size_t pos;
    size_t skip_to;
    text_rules_sign sign;
    bool at_line_start;
    bool was_line_start;
    uint8_t reserved[6];
} text_rules_price_step_state;

static bool text_rules_price_check_at(text_rules_cursor *cursor, text_rules_price_step_state *step,
                                      text_rules_place *out_place) {
    if (step->sign.kind != TEXT_RULES_SIGN_OTHER) {
        return false;
    }
    if (text_rules_free_phrase_at(cursor, step->pos, out_place)) {
        return true;
    }
    if (text_rules_left_boundary_ok(cursor->text, step->pos) &&
        text_rules_price_num_first(cursor, step->pos, out_place, &step->skip_to)) {
        return true;
    }
    return text_rules_price_cur_first(cursor, step->pos, out_place);
}

static bool text_rules_price_input_ok(text_rules_span text, text_rules_answer *out) {
    size_t bad_offset = 0;
    if (out == NULL) {
        return false;
    }
    text_rules_answer_clear(out);
    if (!text_rules_utf8_validate(text, &bad_offset)) {
        text_rules_answer_refuse(out, TEXT_RULES_REFUSE_INVALID_UTF8, bad_offset, 0);
        return false;
    }
    return true;
}

static bool text_rules_price_hit(text_rules_cursor *cursor, text_rules_price_step_state *step,
                                 text_rules_place *place) {
    if (step->was_line_start && text_rules_entry_line_at(cursor, step->pos, place)) {
        return true;
    }
    return text_rules_price_check_at(cursor, step, place);
}

static bool text_rules_price_step(text_rules_cursor *cursor, text_rules_price_step_state *step,
                                  text_rules_answer *out) {
    text_rules_place place = {0};
    step->was_line_start = step->at_line_start;
    step->skip_to = 0;
    text_rules_step(cursor);
    if (!text_rules_sign_at(cursor->text, step->pos, &step->sign)) {
        return false;
    }
    step->at_line_start = step->sign.kind == TEXT_RULES_SIGN_LINE_BREAK;
    if (step->at_line_start) {
        step->pos += step->sign.width;
        return true;
    }
    if (text_rules_price_hit(cursor, step, &place)) {
        text_rules_answer_refuse(out, TEXT_RULES_REFUSE_PRICE, place.offset, place.length);
        return false;
    }
    step->pos = step->skip_to > step->pos ? step->skip_to : (step->pos + step->sign.width);
    return true;
}

void text_rules_scan_prices(text_rules_span text, text_rules_answer *out) {
    text_rules_cursor cursor;
    text_rules_price_step_state step = {.at_line_start = true};
    bool running = true;
    if (!text_rules_price_input_ok(text, out)) {
        return;
    }
    text_rules_cursor_init(&cursor, text, &out->steps);
    while (step.pos < text.length && running) {
        running = text_rules_price_step(&cursor, &step, out);
    }
}
