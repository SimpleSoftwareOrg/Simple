#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/editorial/text_rules/src/text_rules_internal.h"

enum {
    TEXT_RULES_ASCII_UPPER_FIRST = 0x41,
    TEXT_RULES_ASCII_UPPER_LAST = 0x5A,
    TEXT_RULES_ASCII_LOWER_FIRST = 0x61,
    TEXT_RULES_ASCII_LOWER_LAST = 0x7A,
    TEXT_RULES_CYR_UPPER_FIRST = 0x0410,
    TEXT_RULES_CYR_UPPER_LAST = 0x042F,
    TEXT_RULES_CYR_BLOCK_FIRST = 0x0400,
    TEXT_RULES_CYR_BLOCK_LAST = 0x04FF,
    TEXT_RULES_CASE_STEP = 0x20,
    TEXT_RULES_UTF8_MAX_BYTES = 4,
    TEXT_RULES_CONT_MASK = 0x3F,
    TEXT_RULES_LEAD_PAYLOAD = 0x7F
};

void text_rules_answer_clear(text_rules_answer *answer) {
    memset(answer, 0, sizeof *answer);
    answer->allowed = 1u;
    answer->reason = TEXT_RULES_OK;
}

void text_rules_answer_refuse(text_rules_answer *answer, uint8_t reason, size_t offset, size_t length) {
    uint64_t saved_steps = answer->steps;
    memset(answer, 0, sizeof *answer);
    answer->steps = saved_steps;
    answer->allowed = 0u;
    answer->reason = reason;
    answer->match_offset = offset;
    answer->match_len = length;
}

void text_rules_cursor_init(text_rules_cursor *cursor, text_rules_span text, uint64_t *steps) {
    memset(cursor, 0, sizeof *cursor);
    cursor->text = text;
    cursor->steps = steps;
}

void text_rules_step(text_rules_cursor *cursor) {
    if (cursor->steps != NULL) {
        *cursor->steps += 1u;
    }
}

static uint32_t text_rules_decode_point(const uint8_t *bytes, size_t width) {
    uint32_t point = 0;
    if (width == 1u) {
        return bytes[0];
    }
    point = (uint32_t)(bytes[0] & (TEXT_RULES_LEAD_PAYLOAD >> width));
    for (size_t idx = 1u; idx < width; idx++) {
        point = (point << 6u) | (uint32_t)(bytes[idx] & TEXT_RULES_CONT_MASK);
    }
    return point;
}

size_t text_rules_utf8_next(text_rules_span text, size_t offset, uint32_t *codepoint) {
    size_t width = 0;
    if (text.bytes == NULL || offset >= text.length) {
        return 0;
    }
    width = json_utf8_seq_len(text.bytes + offset, text.length - offset);
    if (width == 0) {
        return 0;
    }
    *codepoint = text_rules_decode_point(text.bytes + offset, width);
    return width;
}

bool text_rules_utf8_validate(text_rules_span text, size_t *bad_offset) {
    size_t pos = 0;
    if (text.length > 0 && text.bytes == NULL) {
        *bad_offset = 0;
        return false;
    }
    while (pos < text.length) {
        uint32_t point = 0;
        size_t width = text_rules_utf8_next(text, pos, &point);
        if (width == 0) {
            *bad_offset = pos;
            return false;
        }
        pos += width;
    }
    return true;
}

uint32_t text_rules_fold_cp(uint32_t codepoint) {
    if (codepoint >= TEXT_RULES_ASCII_UPPER_FIRST && codepoint <= TEXT_RULES_ASCII_UPPER_LAST) {
        return codepoint + TEXT_RULES_CASE_STEP;
    }
    if (codepoint >= TEXT_RULES_CYR_UPPER_FIRST && codepoint <= TEXT_RULES_CYR_UPPER_LAST) {
        return codepoint + TEXT_RULES_CASE_STEP;
    }
    return codepoint;
}

bool text_rules_is_word_cp(uint32_t codepoint) {
    if (codepoint >= TEXT_RULES_ASCII_UPPER_FIRST && codepoint <= TEXT_RULES_ASCII_UPPER_LAST) {
        return true;
    }
    if (codepoint >= TEXT_RULES_ASCII_LOWER_FIRST && codepoint <= TEXT_RULES_ASCII_LOWER_LAST) {
        return true;
    }
    if ((codepoint >= '0' && codepoint <= '9') || codepoint == '_') {
        return true;
    }
    return codepoint >= TEXT_RULES_CYR_BLOCK_FIRST && codepoint <= TEXT_RULES_CYR_BLOCK_LAST;
}

bool text_rules_is_ascii_digit(uint8_t byte) {
    return byte >= '0' && byte <= '9';
}

bool text_rules_terms_equal(text_rules_span left, text_rules_span right) {
    size_t left_pos = 0;
    size_t right_pos = 0;
    while (left_pos < left.length && right_pos < right.length) {
        uint32_t left_point = 0;
        uint32_t right_point = 0;
        size_t left_width = text_rules_utf8_next(left, left_pos, &left_point);
        size_t right_width = text_rules_utf8_next(right, right_pos, &right_point);
        if (left_width == 0 || right_width == 0) {
            return false;
        }
        if (text_rules_fold_cp(left_point) != text_rules_fold_cp(right_point)) {
            return false;
        }
        left_pos += left_width;
        right_pos += right_width;
    }
    return left_pos == left.length && right_pos == right.length;
}

static text_rules_sign_kind text_rules_classify(text_rules_span text, size_t offset, size_t width, uint32_t point) {
    if (point == '\n' || point == '\r') {
        return TEXT_RULES_SIGN_LINE_BREAK;
    }
    if (point == ' ' || point == '\t') {
        return TEXT_RULES_SIGN_HARD_SPACE;
    }
    if (json_utf8_blank(text.bytes + offset, width) != JSON_UTF8_NOT_BLANK) {
        return TEXT_RULES_SIGN_SOFT_SPACE;
    }
    if (json_utf8_hidden(text.bytes + offset, width) && !json_utf8_in_emoji(text.bytes, text.length, offset)) {
        return TEXT_RULES_SIGN_UNSEEN;
    }
    return TEXT_RULES_SIGN_OTHER;
}

bool text_rules_sign_at(text_rules_span text, size_t offset, text_rules_sign *out) {
    uint32_t point = 0;
    size_t width = text_rules_utf8_next(text, offset, &point);
    if (width == 0) {
        return false;
    }
    out->width = width;
    out->codepoint = point;
    out->kind = text_rules_classify(text, offset, width, point);
    return true;
}

bool text_rules_is_soft_kind(text_rules_sign_kind kind) {
    return kind == TEXT_RULES_SIGN_SOFT_SPACE || kind == TEXT_RULES_SIGN_UNSEEN;
}

bool text_rules_is_sep_kind(text_rules_sign_kind kind) {
    return kind != TEXT_RULES_SIGN_OTHER;
}

static bool text_rules_prev_sign(text_rules_span text, size_t offset, text_rules_sign *out) {
    size_t max_back = offset < TEXT_RULES_UTF8_MAX_BYTES ? offset : TEXT_RULES_UTF8_MAX_BYTES;
    if (offset == 0 || text.bytes == NULL) {
        return false;
    }
    for (size_t back = 1u; back <= max_back; back++) {
        size_t start = offset - back;
        size_t width = json_utf8_seq_len(text.bytes + start, offset - start);
        if (width == back) {
            return text_rules_sign_at(text, start, out);
        }
    }
    return false;
}

bool text_rules_prev_is_word(text_rules_span text, size_t offset) {
    text_rules_sign prev = {0};
    if (!text_rules_prev_sign(text, offset, &prev)) {
        return false;
    }
    return text_rules_is_word_cp(prev.codepoint);
}

bool text_rules_left_boundary_ok(text_rules_span text, size_t offset) {
    text_rules_sign prev = {0};
    if (!text_rules_prev_sign(text, offset, &prev)) {
        return true;
    }
    if (text_rules_is_soft_kind(prev.kind)) {
        return true;
    }
    return !text_rules_is_word_cp(prev.codepoint);
}

bool text_rules_right_boundary_ok(text_rules_span text, size_t offset) {
    text_rules_sign next = {0};
    if (!text_rules_sign_at(text, offset, &next)) {
        return true;
    }
    if (text_rules_is_soft_kind(next.kind)) {
        return true;
    }
    return !text_rules_is_word_cp(next.codepoint);
}

size_t text_rules_skip_soft(text_rules_cursor *cursor, size_t offset) {
    size_t pos = offset;
    if (cursor->soft_cached && offset >= cursor->soft_start && offset <= cursor->soft_end) {
        return cursor->soft_end;
    }
    while (pos < cursor->text.length) {
        text_rules_sign sign = {0};
        text_rules_step(cursor);
        if (!text_rules_sign_at(cursor->text, pos, &sign) || !text_rules_is_soft_kind(sign.kind)) {
            break;
        }
        pos += sign.width;
    }
    cursor->soft_start = offset;
    cursor->soft_end = pos;
    cursor->soft_cached = true;
    return pos;
}

static size_t text_rules_consume_break(text_rules_span text, size_t pos, text_rules_sign sign) {
    if (sign.codepoint == '\r' && pos + 1u < text.length && text.bytes[pos + 1u] == '\n') {
        return pos + 2u;
    }
    return pos + sign.width;
}

static size_t text_rules_scan_sep_run(text_rules_cursor *cursor, size_t offset, uint32_t *breaks) {
    size_t pos = offset;
    while (pos < cursor->text.length) {
        text_rules_sign sign = {0};
        text_rules_step(cursor);
        if (!text_rules_sign_at(cursor->text, pos, &sign) || !text_rules_is_sep_kind(sign.kind)) {
            break;
        }
        if (sign.kind == TEXT_RULES_SIGN_LINE_BREAK) {
            *breaks += 1u;
            pos = text_rules_consume_break(cursor->text, pos, sign);
            continue;
        }
        pos += sign.width;
    }
    return pos;
}

size_t text_rules_skip_sep(text_rules_cursor *cursor, size_t offset, bool *valid) {
    uint32_t breaks = 0;
    size_t end = 0;
    if (cursor->sep_cached && offset == cursor->sep_start) {
        *valid = cursor->sep_valid;
        return cursor->sep_end;
    }
    end = text_rules_scan_sep_run(cursor, offset, &breaks);
    *valid = breaks <= 1u;
    cursor->sep_start = offset;
    cursor->sep_end = end;
    cursor->sep_valid = *valid;
    cursor->sep_cached = true;
    return end;
}

size_t text_rules_skip_horiz(text_rules_cursor *cursor, size_t offset) {
    size_t pos = offset;
    while (pos < cursor->text.length) {
        text_rules_sign sign = {0};
        text_rules_step(cursor);
        if (!text_rules_sign_at(cursor->text, pos, &sign)) {
            break;
        }
        if (sign.kind == TEXT_RULES_SIGN_OTHER || sign.kind == TEXT_RULES_SIGN_LINE_BREAK) {
            break;
        }
        pos += sign.width;
    }
    return pos;
}

static bool text_rules_word_step(text_rules_cursor *cursor, text_rules_span word, size_t *text_pos, size_t *word_pos) {
    uint32_t expected = 0;
    text_rules_sign found = {0};
    size_t word_width = text_rules_utf8_next(word, *word_pos, &expected);
    if (*word_pos > 0) {
        *text_pos = text_rules_skip_soft(cursor, *text_pos);
    }
    text_rules_step(cursor);
    if (word_width == 0 || !text_rules_sign_at(cursor->text, *text_pos, &found)) {
        return false;
    }
    if (text_rules_fold_cp(found.codepoint) != text_rules_fold_cp(expected)) {
        return false;
    }
    *word_pos += word_width;
    *text_pos += found.width;
    return true;
}

bool text_rules_match_folded_word(text_rules_cursor *cursor, size_t offset, text_rules_span word, size_t *out_end) {
    size_t text_pos = offset;
    size_t word_pos = 0;
    while (word_pos < word.length) {
        if (!text_rules_word_step(cursor, word, &text_pos, &word_pos)) {
            return false;
        }
    }
    *out_end = text_pos;
    return true;
}
