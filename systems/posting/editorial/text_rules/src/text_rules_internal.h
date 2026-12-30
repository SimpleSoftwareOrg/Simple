#ifndef SYSTEMS_POSTING_EDITORIAL_TEXT_RULES_SRC_TEXT_RULES_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_TEXT_RULES_SRC_TEXT_RULES_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/text_rules/text_rules.h"

enum {
    TEXT_RULES_DAY_DIGITS_MAX = 2,
    TEXT_RULES_MONTH_DIGITS_MAX = 2,
    TEXT_RULES_YEAR_DIGITS = 4,
    TEXT_RULES_SHORT_YEAR_DIGITS = 2,
    TEXT_RULES_DAY_LAST = 31,
    TEXT_RULES_MONTH_LAST = 12
};

typedef enum text_rules_sign_kind {
    TEXT_RULES_SIGN_OTHER = 0,
    TEXT_RULES_SIGN_HARD_SPACE = 1,
    TEXT_RULES_SIGN_SOFT_SPACE = 2,
    TEXT_RULES_SIGN_UNSEEN = 3,
    TEXT_RULES_SIGN_LINE_BREAK = 4
} text_rules_sign_kind;

typedef struct text_rules_sign {
    size_t width;
    uint32_t codepoint;
    text_rules_sign_kind kind;
} text_rules_sign;

typedef struct text_rules_cursor {
    text_rules_span text;
    uint64_t *steps;
    size_t soft_start;
    size_t soft_end;
    size_t sep_start;
    size_t sep_end;
    bool sep_valid;
    bool soft_cached;
    bool sep_cached;
    bool reserved[5];
} text_rules_cursor;

typedef struct text_rules_num_res {
    size_t end;
    size_t digits;
    size_t run_end;
    bool ok_price;
    uint8_t reserved[7];
} text_rules_num_res;

void text_rules_answer_clear(text_rules_answer *answer);
void text_rules_answer_refuse(text_rules_answer *answer, uint8_t reason, size_t offset, size_t length);
void text_rules_cursor_init(text_rules_cursor *cursor, text_rules_span text, uint64_t *steps);
void text_rules_step(text_rules_cursor *cursor);

__attribute__((warn_unused_result)) bool text_rules_sign_at(text_rules_span text, size_t offset, text_rules_sign *out);
__attribute__((warn_unused_result)) bool text_rules_is_soft_kind(text_rules_sign_kind kind);
__attribute__((warn_unused_result)) bool text_rules_is_sep_kind(text_rules_sign_kind kind);
__attribute__((warn_unused_result)) size_t text_rules_skip_soft(text_rules_cursor *cursor, size_t offset);
__attribute__((warn_unused_result)) size_t text_rules_skip_sep(text_rules_cursor *cursor, size_t offset, bool *valid);
__attribute__((warn_unused_result)) size_t text_rules_skip_horiz(text_rules_cursor *cursor, size_t offset);

__attribute__((warn_unused_result)) bool text_rules_left_boundary_ok(text_rules_span text, size_t offset);
__attribute__((warn_unused_result)) bool text_rules_right_boundary_ok(text_rules_span text, size_t offset);
__attribute__((warn_unused_result)) bool text_rules_prev_is_word(text_rules_span text, size_t offset);
__attribute__((warn_unused_result)) bool text_rules_match_folded_word(text_rules_cursor *cursor, size_t offset, text_rules_span word, size_t *out_end);
__attribute__((warn_unused_result)) bool text_rules_is_ascii_digit(uint8_t byte);

__attribute__((warn_unused_result)) size_t text_rules_read_small_num(text_rules_cursor *cursor, size_t offset, size_t *digits, uint32_t *value);
__attribute__((warn_unused_result)) size_t text_rules_exempt_day_month(text_rules_cursor *cursor, size_t after_first, size_t first_len,
                                                                       uint32_t first_val);
__attribute__((warn_unused_result)) size_t text_rules_exempt_month_day(text_rules_cursor *cursor, size_t offset);

__attribute__((warn_unused_result)) text_rules_num_res text_rules_match_number(text_rules_cursor *cursor, size_t offset);
__attribute__((warn_unused_result)) size_t text_rules_match_currency_at(text_rules_cursor *cursor, size_t offset, bool *is_symbol);
__attribute__((warn_unused_result)) bool text_rules_entry_line_at(text_rules_cursor *cursor, size_t offset, text_rules_place *out_place);
__attribute__((warn_unused_result)) bool text_rules_free_phrase_at(text_rules_cursor *cursor, size_t offset, text_rules_place *out_place);

#endif
