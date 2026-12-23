#ifndef SYSTEMS_POSTING_EDITORIAL_LIVE_WORDS_LIVE_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_LIVE_WORDS_LIVE_WORDS_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/posting_lines/posting_lines.h"

typedef struct live_words_case {
    uint8_t reason;
    uint8_t post_state;
    uint8_t can_edit;
    uint8_t can_delete;
    uint8_t is_kept;
    uint8_t is_typed;
} live_words_case;

bool live_words_covers(uint8_t alert_kind, uint8_t reason);
const char *live_words_action(const live_words_case *item);
const char *live_words_left(bool is_double);
void live_words_typed_change(posting_view_buf *buf);
void live_words_look_first(posting_view_buf *buf, core_str_t number);
void live_words_left_do(posting_view_buf *buf, const live_words_case *item);
void live_words_do(posting_view_buf *buf, const live_words_case *item);

#endif
