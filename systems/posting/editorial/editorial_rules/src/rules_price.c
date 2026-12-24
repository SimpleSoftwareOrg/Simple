#include <string.h>

#include "systems/posting/editorial/editorial_rules/src/rules_internal.h"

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

static bool whole_price_mark(rules_span text, size_t offset) {
    if (offset + 1u >= text.length || text.bytes[offset + 1u] != '-') return false;
    return text.bytes[offset] == '.' || text.bytes[offset] == ',';
}

static size_t match_number(rules_span text, size_t offset) {
    size_t int_end = match_digits_run(text, offset, text.length - offset);
    size_t frac_end = 0;
    if (int_end == offset) {
        return 0;
    }
    if (whole_price_mark(text, int_end)) return int_end + 2u;
    if (int_end + 1u < text.length && (text.bytes[int_end] == '.' || text.bytes[int_end] == ',')) {
        frac_end = match_digits_run(text, int_end + 1u, text.length - (int_end + 1u));
        if (frac_end > int_end + 1u) {
            return frac_end;
        }
    }
    return int_end;
}

static bool match_folded_seq(rules_span text, size_t offset, rules_span seq, size_t *out_end) {
    size_t cursor = offset;
    for (size_t index = 0; index < seq.length; index++) {
        uint32_t codepoint = 0;
        uint32_t expected = 0;
        cursor = index == 0 ? cursor : rules_narrow_skip(text, cursor);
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

typedef struct price_currency {
    const char *word;
    bool symbol;
    bool apart;
    bool dotted;
} price_currency;

static const price_currency CURRENCIES[] = {
    {.word = "\xe2\x82\xac", .symbol = true},
    {.word = "us$", .symbol = true},
    {.word = "$", .symbol = true},
    {.word = "usd"},
    {.word = "dollars", .apart = true},
    {.word = "dollar", .apart = true},
    {.word = "\xd0\xb4\xd0\xbe\xd0\xbb\xd0\xb0\xd1\x80\xd0\xb0", .apart = true},
    {.word = "\xd0\xb4\xd0\xbe\xd0\xbb\xd0\xb0\xd1\x80\xd0\xb8", .apart = true},
    {.word = "\xd0\xb4\xd0\xbe\xd0\xbb\xd0\xb0\xd1\x80", .apart = true},
    {.word = "\xd0\xb5\xd0\xb2\xd1\x80\xd0\xb0", .apart = true},
    {.word = "euros", .apart = true},
    {.word = "euro", .apart = true},
    {.word = "eur"},
    {.word = "bgn"},
    {.word = "\xd0\xb5\xd0\xb2\xd1\x80\xd0\xbe", .apart = true},
    {.word = "\xd0\xbb\xd0\xb5\xd0\xb2\xd0\xb0", .apart = true},
    {.word = "\xd0\xbb\xd0\xb5\xd0\xb2", .apart = true},
    {.word = "lv", .dotted = true},
    {.word = "\xd0\xbb\xd0\xb2", .dotted = true}};

static size_t match_currency(rules_span text, size_t offset, const price_currency *currency) {
    rules_span seq = {.bytes = (const uint8_t *)currency->word, .length = strlen(currency->word)};
    size_t end_off = 0;
    if (!match_folded_seq(text, offset, seq, &end_off)) return 0;
    if (currency->dotted && end_off < text.length && text.bytes[end_off] == '.') return end_off + 1u;
    return end_off;
}

static bool boundary_after_ok(rules_span text, size_t end_off) {
    uint32_t next_cp = 0;
    if (end_off >= text.length) {
        return true;
    }
    if (rules_utf8_next(text.bytes, text.length, end_off, &next_cp) == 0) {
        return false;
    }
    return !rules_is_word_cp(next_cp);
}

static bool price_num_first(rules_span text, size_t offset, size_t *out_end) {
    size_t num_end = match_number(text, offset);
    if (num_end == 0) {
        return false;
    }
    size_t cur_start = rules_signs_from(text, num_end).end;
    for (size_t index = 0; index < sizeof CURRENCIES / sizeof CURRENCIES[0]; index++) {
        size_t cur_end = match_currency(text, cur_start, &CURRENCIES[index]);
        if (cur_end != 0 && (CURRENCIES[index].symbol || boundary_after_ok(text, cur_end))) {
            *out_end = cur_end;
            return true;
        }
    }
    return false;
}

static bool number_follows(rules_span text, size_t cur_end, bool apart, size_t *out_end) {
    size_t num_start = rules_signs_from(text, cur_end).end;
    if (apart && num_start == cur_end) return false;
    size_t num_end = match_number(text, num_start);
    if (num_end == 0 || !boundary_after_ok(text, num_end)) return false;
    *out_end = num_end;
    return true;
}

static bool price_cur_first(rules_span text, size_t offset, size_t *out_end) {
    for (size_t index = 0; index < sizeof CURRENCIES / sizeof CURRENCIES[0]; index++) {
        size_t cur_end = match_currency(text, offset, &CURRENCIES[index]);
        if (cur_end != 0 && number_follows(text, cur_end, CURRENCIES[index].apart, out_end)) return true;
    }
    return false;
}

void rules_scan_prices(rules_span text, rules_text_answer *out) {
    size_t offset = 0;
    while (offset < text.length) {
        uint32_t codepoint = 0;
        size_t width = rules_utf8_next(text.bytes, text.length, offset, &codepoint);
        size_t end_off = 0;
        if (width == 0) {
            rules_answer_refuse(out, RULES_REFUSE_INVALID_UTF8, rules_size_to_u32(offset), 0);
            return;
        }
        if (!rules_prev_is_word(text.bytes, offset) &&
            (price_num_first(text, offset, &end_off) || price_cur_first(text, offset, &end_off))) {
            rules_answer_refuse(out, RULES_REFUSE_PRICE, rules_size_to_u32(offset),
                                rules_size_to_u32(end_off - offset));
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
