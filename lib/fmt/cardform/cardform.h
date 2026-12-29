#ifndef LIB_FMT_CARDFORM_CARDFORM_H
#define LIB_FMT_CARDFORM_CARDFORM_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    CARDFORM_BYTES = 16384,
    CARDFORM_WORDS_BYTES = 4096,
    CARDFORM_TEXT_BYTES = 256,
    CARDFORM_CARDS = 6,
    CARDFORM_LINES = 43
};

typedef enum cardform_kind {
    CARDFORM_NO_KIND = 0,
    CARDFORM_REQUEST,
    CARDFORM_FIGURE,
    CARDFORM_LIST,
    CARDFORM_DIFFERENCE,
    CARDFORM_MOCKUP,
    CARDFORM_QUESTION,
    CARDFORM_KINDS
} cardform_kind;

typedef enum cardform_field {
    CARDFORM_LINE = 0,
    CARDFORM_ASK,
    CARDFORM_NAME,
    CARDFORM_VALUE,
    CARDFORM_UNIT,
    CARDFORM_TIME,
    CARDFORM_SOURCE,
    CARDFORM_POINT,
    CARDFORM_TITLE,
    CARDFORM_ROW,
    CARDFORM_BEFORE,
    CARDFORM_AFTER,
    CARDFORM_PAPER,
    CARDFORM_CHANGE,
    CARDFORM_SAME,
    CARDFORM_MINUS,
    CARDFORM_PLUS,
    CARDFORM_VARIANT,
    CARDFORM_PAGE,
    CARDFORM_ANSWER,
    CARDFORM_FIELDS
} cardform_field;

typedef enum cardform_reason {
    CARDFORM_OK = 0,
    CARDFORM_BAD_ARGUMENT,
    CARDFORM_BAD_SIZE,
    CARDFORM_BAD_BYTE,
    CARDFORM_CUT,
    CARDFORM_BAD_VERSION,
    CARDFORM_NO_WORDS,
    CARDFORM_LONG_WORDS,
    CARDFORM_UNKNOWN_KIND,
    CARDFORM_UNKNOWN_WORD,
    CARDFORM_BAD_SPACE,
    CARDFORM_BAD_NUMBER,
    CARDFORM_BAD_VALUE,
    CARDFORM_BAD_TIME,
    CARDFORM_BAD_QUOTE,
    CARDFORM_NO_TEXT,
    CARDFORM_LONG_TEXT,
    CARDFORM_TOO_MANY,
    CARDFORM_MISSING,
    CARDFORM_REASONS
} cardform_reason;

typedef struct cardform_line {
    core_str_t text;
    uint64_t number;
    uint64_t quote;
    cardform_field field;
} cardform_line;

typedef struct cardform_card {
    cardform_kind kind;
    uint32_t count;
    cardform_line lines[CARDFORM_LINES];
} cardform_card;

typedef struct cardform {
    core_str_t words;
    uint32_t count;
    cardform_card cards[CARDFORM_CARDS];
} cardform;

typedef struct cardform_refusal {
    cardform_reason reason;
    uint32_t line;
    uint32_t column;
    const char *expected;
} cardform_refusal;

__attribute__((warn_unused_result)) bool cardform_read(core_str_t text, cardform *answer, cardform_refusal *why);
__attribute__((warn_unused_result)) bool cardform_write(const cardform *answer, core_buf_t *into);
__attribute__((warn_unused_result)) const cardform_line *cardform_next(const cardform_card *card, cardform_field field, const cardform_line *after);

#endif
