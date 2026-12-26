#ifndef SYSTEMS_POSTING_SHARED_POSTING_CALLS_POSTING_CALLS_H
#define SYSTEMS_POSTING_SHARED_POSTING_CALLS_POSTING_CALLS_H

#include <stdint.h>

#include "systems/posting/shared/posting_book/posting_book.h"

enum {
    POSTING_CALLS_SEND = 1,
    POSTING_CALLS_EDIT = 2,
    POSTING_CALLS_DELETE = 3,
    POSTING_CALLS_PUBLISH = 6
};

enum { POSTING_CALLS_CONTAINER = 1, POSTING_CALLS_NOT_SENT = 1 };

enum {
    POSTING_CALLS_LIVE = 1,
    POSTING_CALLS_RATE_LIMITED = 3,
    POSTING_CALLS_QUEUE_BUSY = 4,
    POSTING_CALLS_CONTENT_REFUSED = 5,
    POSTING_CALLS_AUTH_REFUSED = 6,
    POSTING_CALLS_UNKNOWN = 7
};

typedef struct posting_calls_end {
    uint16_t operation;
    uint16_t http_status;
    uint8_t step;
    uint8_t result;
    uint8_t outcome;
    uint8_t reserved;
} posting_calls_end;

void posting_calls_note_started(posting_book_pub *pub, uint16_t operation);
void posting_calls_note_left(posting_book_pub *pub, uint16_t operation);
void posting_calls_note_ended(posting_book_pub *pub, const posting_calls_end *end);

#endif
