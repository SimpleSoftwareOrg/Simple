#ifndef SYSTEMS_POSTING_EDITORIAL_LIVE_WORDS_LIVE_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_LIVE_WORDS_LIVE_WORDS_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/posting_lines/posting_lines.h"

enum {
    LIVE_WORDS_APPROVE_NOT_ASKED = 0,
    LIVE_WORDS_APPROVE_TAKES = 1,
    LIVE_WORDS_APPROVE_REFUSES = 2
};

typedef struct live_words_case {
    core_str_t number;
    uint8_t reason;
    uint8_t post_state;
    uint8_t can_edit;
    uint8_t can_delete;
    uint8_t is_kept;
    uint8_t is_typed;
    uint8_t is_moved;
    uint8_t is_begun;
    uint8_t is_ended;
    uint8_t is_withdrawn;
    uint8_t is_apart;
    uint8_t approve_verdict;
    uint8_t reserved[4];
} live_words_case;

__attribute__((warn_unused_result)) bool live_words_covers(uint8_t alert_kind, uint8_t reason);
__attribute__((warn_unused_result)) const char *live_words_action(const live_words_case *item);
__attribute__((warn_unused_result)) const char *live_words_mark(const live_words_case *item);
__attribute__((warn_unused_result)) const char *live_words_left(bool is_double);
__attribute__((warn_unused_result)) const char *live_words_left_action(const live_words_case *item);
__attribute__((warn_unused_result)) const char *live_words_left_mark(const live_words_case *item);
void live_words_typed_change(posting_view_buf *buf);
void live_words_typed_left(posting_view_buf *buf);
void live_words_typed_not_found(posting_view_buf *buf);
void live_words_typed_step(posting_view_buf *buf, const live_words_case *item, const char *step);
void live_words_left_do(posting_view_buf *buf, const live_words_case *item);
void live_words_do(posting_view_buf *buf, const live_words_case *item);
__attribute__((warn_unused_result)) uint8_t live_words_sends(const live_words_case *item);
__attribute__((warn_unused_result)) uint8_t live_words_left_sends(const live_words_case *item);

#endif
