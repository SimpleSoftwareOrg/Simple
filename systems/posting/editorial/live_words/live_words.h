#ifndef SYSTEMS_POSTING_EDITORIAL_LIVE_WORDS_LIVE_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_LIVE_WORDS_LIVE_WORDS_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/posting_lines/posting_lines.h"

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
    uint8_t is_soon;
    uint8_t reserved[6];
} live_words_case;

typedef struct live_words_match {
    core_str_t number;
    core_str_t text;
    uint8_t is_changed;
    uint8_t is_withdrawn;
    uint8_t is_cut;
    uint8_t is_new_held;
    uint8_t reserved[4];
} live_words_match;

bool live_words_covers(uint8_t alert_kind, uint8_t reason);
const char *live_words_action(const live_words_case *item);
const char *live_words_left(bool is_double);
void live_words_typed_change(posting_view_buf *buf);
void live_words_typed_left(posting_view_buf *buf);
void live_words_typed_not_found(posting_view_buf *buf);
void live_words_typed_step(posting_view_buf *buf, const live_words_case *item, const char *step);
void live_words_found(posting_view_buf *buf, const live_words_match *item);
void live_words_found_do(posting_view_buf *buf, const live_words_match *item);
void live_words_left_do(posting_view_buf *buf, const live_words_case *item);
void live_words_do(posting_view_buf *buf, const live_words_case *item);

#endif
