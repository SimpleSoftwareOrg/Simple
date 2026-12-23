#include "systems/posting/editorial/editorial_rules/src/rules_internal.h"

enum {
    EURO_SIGN_CP = 0x20AC
};

size_t rules_skip_spaces(rules_span text, size_t offset) {
    size_t cursor = offset;
    while (cursor < text.length) {
        uint32_t codepoint = 0;
        size_t width = rules_utf8_next(text.bytes, text.length, cursor, &codepoint);
        if (width == 0 || !rules_is_space_cp(codepoint)) {
            break;
        }
        cursor += width;
    }
    return cursor;
}

static size_t match_digits_run(rules_span text, size_t offset, size_t max_digits) {
    size_t cursor = offset;
    size_t count = 0;
    while (cursor < text.length && count < max_digits) {
        uint8_t byte = text.bytes[cursor];
        if (byte < '0' || byte > '9') {
            break;
        }
        cursor += 1u;
        count += 1u;
    }
    return cursor;
}

static size_t match_number(rules_span text, size_t offset) {
    size_t int_end = match_digits_run(text, offset, text.length - offset);
    size_t frac_end = 0;
    if (int_end == offset) {
        return 0;
    }
    if (int_end + 1u < text.length && (text.bytes[int_end] == '.' || text.bytes[int_end] == ',')) {
        frac_end = match_digits_run(text, int_end + 1u, text.length - (int_end + 1u));
        if (frac_end > int_end + 1u) {
            return frac_end;
        }
    }
    return int_end;
}

bool rules_match_folded(rules_span text, size_t offset, rules_span seq, size_t *out_end) {
    size_t cursor = offset;
    for (size_t index = 0; index < seq.length; index++) {
        uint32_t codepoint = 0;
        uint32_t expected = 0;
        size_t width = rules_utf8_next(text.bytes, text.length, cursor, &codepoint);
        size_t seq_w = rules_utf8_next(seq.bytes, seq.length, index, &expected);
        if (width == 0 || seq_w == 0 || rules_fold_cp(codepoint) != expected) {
            return false;
        }
        index += seq_w - 1u;
        cursor += width;
    }
    *out_end = cursor;
    return true;
}

bool rules_price_starts_word(rules_span text, size_t offset) {
    return offset == 0 || text.bytes[offset - 1u] == '_' || !rules_prev_is_word(text.bytes, offset);
}

bool rules_price_ends_word(rules_span text, size_t end_off) {
    return (end_off < text.length && text.bytes[end_off] == '_') || rules_ends_word(text, end_off);
}

static size_t match_lev_word(rules_span text, size_t offset, bool allow_dot) {
    static const uint8_t lev_lat[2] = {'l', 'v'};
    static const uint8_t lev_cyr[4] = {0xD0, 0xBB, 0xD0, 0xB2};
    static const uint8_t leva_cyr[8] = {0xD0, 0xBB, 0xD0, 0xB5, 0xD0, 0xB2, 0xD0, 0xB0};
    rules_span lat = {.bytes = lev_lat, .length = sizeof lev_lat};
    rules_span cyr = {.bytes = lev_cyr, .length = sizeof lev_cyr};
    rules_span leva = {.bytes = leva_cyr, .length = sizeof leva_cyr};
    size_t end_off = 0;
    if (rules_match_folded(text, offset, leva, &end_off)) {
        return end_off;
    }
    if (!rules_match_folded(text, offset, lat, &end_off) && !rules_match_folded(text, offset, cyr, &end_off)) {
        return 0;
    }
    if (allow_dot && end_off < text.length && text.bytes[end_off] == '.') {
        return end_off + 1u;
    }
    return end_off;
}

static size_t match_currency_word(rules_span text, size_t offset, bool allow_dot) {
    static const uint8_t eur_seq[3] = {'e', 'u', 'r'};
    static const uint8_t bgn_seq[3] = {'b', 'g', 'n'};
    rules_span eur = {.bytes = eur_seq, .length = sizeof eur_seq};
    rules_span bgn = {.bytes = bgn_seq, .length = sizeof bgn_seq};
    size_t end_off = 0;
    if (rules_match_folded(text, offset, eur, &end_off)) {
        return end_off;
    }
    if (rules_match_folded(text, offset, bgn, &end_off)) {
        return end_off;
    }
    return match_lev_word(text, offset, allow_dot);
}

static size_t match_currency(rules_span text, size_t offset, bool allow_dot, bool *is_symbol) {
    uint32_t codepoint = 0;
    size_t width = rules_utf8_next(text.bytes, text.length, offset, &codepoint);
    if (width == 0) {
        return 0;
    }
    if (codepoint == EURO_SIGN_CP) {
        *is_symbol = true;
        return offset + width;
    }
    *is_symbol = false;
    return match_currency_word(text, offset, allow_dot);
}

static size_t currency_word_end(rules_span text, size_t end_off) {
    if (rules_price_ends_word(text, end_off)) {
        return end_off;
    }
    if (text.bytes[end_off - 1u] == '.' && rules_price_ends_word(text, end_off - 1u)) {
        return end_off - 1u;
    }
    return 0;
}

static size_t amount_end(rules_span text, size_t num_start) {
    size_t num_end = match_number(text, num_start);
    if (num_end == 0 || rules_price_ends_word(text, num_end)) {
        return num_end;
    }
    num_end = match_digits_run(text, num_start, text.length - num_start);
    return rules_price_ends_word(text, num_end) ? num_end : 0;
}

static bool price_num_first(rules_span text, size_t offset, size_t *out_end) {
    size_t num_end = match_number(text, offset);
    size_t cur_start = 0;
    size_t cur_end = 0;
    bool is_symbol = false;
    if (num_end == 0) {
        return false;
    }
    cur_start = rules_skip_spaces(text, num_end);
    cur_end = match_currency(text, cur_start, true, &is_symbol);
    if (cur_end != 0 && !is_symbol) {
        cur_end = currency_word_end(text, cur_end);
    }
    if (cur_end == 0) {
        return false;
    }
    *out_end = cur_end;
    return true;
}

static bool price_cur_first(rules_span text, size_t offset, size_t *out_end) {
    bool is_symbol = false;
    size_t cur_end = match_currency(text, offset, true, &is_symbol);
    size_t num_start = 0;
    size_t num_end = 0;
    if (cur_end == 0) {
        return false;
    }
    num_start = rules_skip_spaces(text, cur_end);
    num_end = amount_end(text, num_start);
    if (num_end == 0) {
        return false;
    }
    *out_end = num_end;
    return true;
}

static bool price_amount_at(rules_span text, size_t offset, rules_match_pos *pos) {
    size_t end_off = 0;
    if (!rules_price_starts_word(text, offset) ||
        (!price_num_first(text, offset, &end_off) && !price_cur_first(text, offset, &end_off))) {
        return false;
    }
    *pos = (rules_match_pos){rules_size_to_u32(offset), rules_size_to_u32(end_off - offset), 0};
    return true;
}

void rules_scan_prices(rules_span text, rules_text_answer *out) {
    size_t offset = 0;
    while (offset < text.length) {
        uint32_t codepoint = 0;
        size_t width = rules_utf8_next(text.bytes, text.length, offset, &codepoint);
        rules_match_pos pos = {0, 0, 0};
        if (width == 0) {
            rules_answer_refuse(out, RULES_REFUSE_INVALID_UTF8, rules_size_to_u32(offset), 0);
            return;
        }
        if (rules_entry_line_at(text, offset, &pos) || rules_free_entry_at(text, offset, &pos) ||
            price_amount_at(text, offset, &pos)) {
            rules_answer_refuse(out, RULES_REFUSE_PRICE, pos.offset, pos.length);
            return;
        }
        offset += width;
    }
}

void rules_check_prices(const uint8_t *bytes, size_t length, rules_text_answer *out) {
    size_t bad_offset = 0;
    rules_span text = {.bytes = bytes, .length = length};
    if (out == NULL) {
        return;
    }
    rules_answer_clear(out);
    if (!rules_utf8_validate(bytes, length, &bad_offset)) {
        rules_answer_refuse(out, RULES_REFUSE_INVALID_UTF8, rules_size_to_u32(bad_offset), 0);
        return;
    }
    rules_scan_prices(text, out);
}
