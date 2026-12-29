#ifndef SYSTEMS_POSTING_EDITORIAL_MISSED_WORDS_MISSED_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_MISSED_WORDS_MISSED_WORDS_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/posting_lines/posting_lines.h"

typedef enum missed_words_cause {
    MISSED_WORDS_SERVER_DOWN = 1,
    MISSED_WORDS_LATE = 2,
    MISSED_WORDS_CHANNEL_OFF = 3,
    MISSED_WORDS_CHANNEL_STOPPED = 4,
    MISSED_WORDS_BEGUN = 5,
    MISSED_WORDS_BY_HAND = 6
} missed_words_cause;

typedef struct missed_words_old {
    uint32_t count;
    uint32_t ahead;
    uint8_t channel;
    uint8_t reserved[7];
} missed_words_old;

typedef struct missed_words_held {
    uint32_t count;
    uint32_t ahead;
    uint32_t waiting;
    uint32_t late;
    uint32_t edits;
    uint32_t refused;
    uint32_t by_hand;
    uint32_t quiet;
    uint8_t channel;
    bool is_disabled;
    bool no_key;
    uint8_t reserved;
} missed_words_held;

void missed_words_why(posting_view_buf *buf, uint8_t cause, uint32_t limit_s);
void missed_words_not_sent(posting_view_buf *buf, const missed_words_old *old);
void missed_words_too_late(posting_view_buf *buf, const missed_words_held *held);
__attribute__((warn_unused_result)) const char *missed_words_over(uint8_t phase);
__attribute__((warn_unused_result)) const char *missed_words_unclear(bool looks);

#endif
