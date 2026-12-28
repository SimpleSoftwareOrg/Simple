#ifndef SYSTEMS_POSTING_SYSTEM_WALKS_TESTS_POSTING_CLAIMS_PAGE_H
#define SYSTEMS_POSTING_SYSTEM_WALKS_TESTS_POSTING_CLAIMS_PAGE_H

#include "systems/posting/system/walks/tests/posting_walk_kit.h"

enum { CLAIMS_WORDS = 256 };

typedef enum claims_kind {
    CLAIMS_NOTHING_BY_ITSELF = 0,
    CLAIMS_GOES_OUT = 1,
    CLAIMS_GOES_OUT_LATER = 2,
    CLAIMS_IS_BEING_SENT = 3,
    CLAIMS_NO_PROMISE = 4,
    CLAIMS_GOES_OUT_AT_THE_LATEST = 5
} claims_kind;

typedef struct claims_page {
    int64_t at_utc;
    claims_kind kind;
    uint32_t rows;
    bool is_by_hand;
    bool is_not_sure;
    bool is_online;
    bool is_not_online;
    bool says_still_online;
    bool is_doubted;
    bool approval_has_why;
    bool waits_unsent;
    char state[32];
    char label[32];
    char row[32];
    char reason[CLAIMS_WORDS];
    char approval[32];
    char says[CLAIMS_WORDS];
    char held[CLAIMS_WORDS];
    char warning[CLAIMS_WORDS];
    char needs[CLAIMS_WORDS];
    char line[CLAIMS_WORDS];
    char place[CLAIMS_WORDS];
} claims_page;

bool claims_read(claims_page *page);

#endif
