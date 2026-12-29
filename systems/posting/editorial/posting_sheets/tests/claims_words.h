#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_SHEETS_TESTS_CLAIMS_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_SHEETS_TESTS_CLAIMS_WORDS_H

#include <stdbool.h>

typedef enum claims_words_kind {
    CLAIMS_WORDS_BY_ITSELF = 0,
    CLAIMS_WORDS_LATER = 1,
    CLAIMS_WORDS_DENIES = 2,
    CLAIMS_WORDS_BY_HAND = 3,
    CLAIMS_WORDS_IN_THE_AIR = 4,
    CLAIMS_WORDS_KEY_NOT_KNOWN = 5,
    CLAIMS_WORDS_DOUBT = 6,
    CLAIMS_WORDS_STILL_ONLINE = 7,
    CLAIMS_WORDS_KINDS = 8
} claims_words_kind;

typedef bool (*claims_words_fn)(const char *part);

__attribute__((warn_unused_result)) bool claims_words_said(claims_words_kind kind, claims_words_fn says);
__attribute__((warn_unused_result)) bool claims_words_in(claims_words_kind kind, const char *text);

#endif
