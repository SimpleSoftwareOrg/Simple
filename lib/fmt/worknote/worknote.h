#ifndef LIB_FMT_WORKNOTE_WORKNOTE_H
#define LIB_FMT_WORKNOTE_WORKNOTE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"

enum {
    WORKNOTE_FILE_MOST = 8192,
    WORKNOTE_LEVELS = 4,
    WORKNOTE_LONG = 1000,
    WORKNOTE_SHORT = 300,
    WORKNOTE_REJECTED_MOST = 6,
    WORKNOTE_CLAIMS_MOST = 3,
    WORKNOTE_QUOTE_LETTERS = 12,
    WORKNOTE_TEXT_MOST = 8704
};

typedef struct worknote_long {
    uint32_t length;
    char bytes[WORKNOTE_LONG];
} worknote_long;

typedef struct worknote_short {
    uint32_t length;
    char bytes[WORKNOTE_SHORT];
} worknote_short;

typedef struct worknote_claim {
    worknote_short says;
    worknote_short quote;
    worknote_short source;
    uint32_t place;
} worknote_claim;

typedef struct worknote {
    worknote_long what;
    worknote_long why;
    uint32_t rejected_count;
    uint32_t claim_count;
    worknote_short rejected[WORKNOTE_REJECTED_MOST];
    worknote_claim claims[WORKNOTE_CLAIMS_MOST];
} worknote;

_Static_assert(sizeof(worknote) == 6588, "a note is 6,588 bytes without a gap");

typedef enum worknote_field {
    WORKNOTE_WHOLE = 0,
    WORKNOTE_WHAT,
    WORKNOTE_WHY,
    WORKNOTE_REJECTED,
    WORKNOTE_CLAIMS,
    WORKNOTE_SAYS,
    WORKNOTE_QUOTE,
    WORKNOTE_SOURCE,
    WORKNOTE_PLACE,
    WORKNOTE_FIELDS
} worknote_field;

typedef enum worknote_fault {
    WORKNOTE_GOOD = 0,
    WORKNOTE_TOO_LONG,
    WORKNOTE_NOT_JSON,
    WORKNOTE_TOO_DEEP,
    WORKNOTE_WRONG_KIND,
    WORKNOTE_MISSING,
    WORKNOTE_TWICE,
    WORKNOTE_TOO_MANY,
    WORKNOTE_BAD_SIGN,
    WORKNOTE_BAD_SOURCE,
    WORKNOTE_BAD_PLACE
} worknote_fault;

typedef struct worknote_refusal {
    worknote_fault fault;
    worknote_field field;
} worknote_refusal;

typedef struct worknote_reader {
    jpull_t parser;
    uint32_t depth;
    uint32_t seen;
    worknote_field field;
    worknote_field part;
    char scratch[WORKNOTE_LONG];
} worknote_reader;

typedef enum worknote_truth { WORKNOTE_NOT_THERE = 0, WORKNOTE_THERE, WORKNOTE_ELSEWHERE } worknote_truth;

typedef struct worknote_found {
    worknote_truth truth;
    size_t place;
} worknote_found;

__attribute__((warn_unused_result)) worknote_refusal worknote_read(worknote_reader *reader, core_str_t file, worknote *note);
__attribute__((warn_unused_result)) const char *worknote_field_name(worknote_field field);
__attribute__((warn_unused_result)) worknote_found worknote_quote_at(core_str_t source, core_str_t quote, size_t place);
__attribute__((warn_unused_result)) const char *worknote_ask(void);
__attribute__((warn_unused_result)) bool worknote_write(const worknote *note, core_buf_t *into);

#endif
