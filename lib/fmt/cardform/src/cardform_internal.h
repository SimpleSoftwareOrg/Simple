#ifndef LIB_FMT_CARDFORM_SRC_CARDFORM_INTERNAL_H
#define LIB_FMT_CARDFORM_SRC_CARDFORM_INTERNAL_H

#include <stddef.h>

#include "lib/fmt/cardform/cardform.h"

enum { CARDFORM_NEEDS = 6 };

typedef enum cardform_type {
    CARDFORM_TYPE_NUMBER = 0,
    CARDFORM_TYPE_SMALL,
    CARDFORM_TYPE_DECIMAL,
    CARDFORM_TYPE_TIME,
    CARDFORM_TYPE_TEXT,
    CARDFORM_TYPE_PLAIN,
    CARDFORM_TYPE_RAW,
    CARDFORM_TYPE_ROW,
    CARDFORM_TYPES
} cardform_type;

typedef struct cardform_row {
    const char *word;
    const char *expected;
    cardform_field field;
    cardform_type type;
} cardform_row;

typedef struct cardform_need {
    const char *expected;
    uint32_t fields;
    uint32_t least;
    uint32_t most;
} cardform_need;

typedef struct cardform_shape {
    const char *word;
    const char *fields;
    cardform_kind kind;
    cardform_need needs[CARDFORM_NEEDS];
} cardform_shape;

typedef struct cardform_scan {
    core_str_t text;
    core_str_t line;
    core_str_t words;
    size_t place;
    uint32_t number;
    uint32_t cards;
    uint32_t lines;
    uint32_t counts[CARDFORM_FIELDS];
    cardform_kind kind;
    cardform *form;
    cardform_refusal *why;
} cardform_scan;

extern const cardform_row cardform_rows[CARDFORM_FIELDS];
extern const cardform_shape cardform_shapes[CARDFORM_KINDS];

__attribute__((warn_unused_result)) const cardform_need *cardform_need_of(cardform_kind kind, cardform_field field);
__attribute__((warn_unused_result)) bool cardform_same(core_str_t text, const char *word);
__attribute__((warn_unused_result)) bool cardform_claims_quote(core_str_t text);
__attribute__((warn_unused_result)) bool cardform_refuse(const cardform_scan *scan, cardform_reason reason, size_t place, const char *expected);
__attribute__((warn_unused_result)) bool cardform_read_value(cardform_scan *scan, cardform_line *line);
__attribute__((warn_unused_result)) bool cardform_scan_text(core_str_t text, cardform_scan *scan);

#endif
