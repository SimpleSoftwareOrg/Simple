#ifndef SYSTEMS_POSTING_EDITORIAL_TEXT_RULES_TEXT_RULES_H
#define SYSTEMS_POSTING_EDITORIAL_TEXT_RULES_TEXT_RULES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    TEXT_RULES_TERM_BYTES_MAX = 64,
    TEXT_RULES_QUOTE_SIGNS_MAX = 60,
    TEXT_RULES_PRICE_DIGITS_MAX = 9
};

enum {
    TEXT_RULES_OK = 0,
    TEXT_RULES_REFUSE_TERM = 1,
    TEXT_RULES_REFUSE_PRICE = 2,
    TEXT_RULES_REFUSE_INVALID_UTF8 = 3
};

typedef struct text_rules_span {
    const uint8_t *bytes;
    size_t length;
} text_rules_span;

typedef struct text_rules_place {
    size_t offset;
    size_t length;
} text_rules_place;

typedef bool (*text_rules_term_get_fn)(const void *context, size_t slot, text_rules_span *out);

typedef struct text_rules_terms {
    const void *context;
    text_rules_term_get_fn get;
    size_t count;
} text_rules_terms;

typedef struct text_rules_answer {
    uint64_t steps;
    size_t match_offset;
    size_t match_len;
    size_t term_slot;
    uint8_t allowed;
    uint8_t reason;
    uint8_t reserved[6];
} text_rules_answer;

__attribute__((warn_unused_result)) size_t text_rules_utf8_next(text_rules_span text, size_t offset, uint32_t *codepoint);
__attribute__((warn_unused_result)) bool text_rules_utf8_validate(text_rules_span text, size_t *bad_offset);
__attribute__((warn_unused_result)) uint32_t text_rules_fold_cp(uint32_t codepoint);
__attribute__((warn_unused_result)) bool text_rules_is_word_cp(uint32_t codepoint);
__attribute__((warn_unused_result)) bool text_rules_terms_equal(text_rules_span left, text_rules_span right);

void text_rules_scan_terms(const text_rules_terms *terms, text_rules_span text, text_rules_answer *out);
void text_rules_scan_prices(text_rules_span text, text_rules_answer *out);
__attribute__((warn_unused_result)) size_t text_rules_quote(text_rules_span text, text_rules_place place, char *out, size_t out_cap);

#endif
