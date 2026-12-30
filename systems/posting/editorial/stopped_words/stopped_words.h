#ifndef SYSTEMS_POSTING_EDITORIAL_STOPPED_WORDS_STOPPED_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_STOPPED_WORDS_STOPPED_WORDS_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/change_held/change_held.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

enum { STOPPED_WORDS_NO_YES = 1, STOPPED_WORDS_HANDED_OVER = 2 };

typedef struct stopped_words_case {
    const uint8_t *post_id;
    const char *key_step;
    uint32_t limit_s;
    change_held_why why;
    uint8_t channel;
    bool stays_off;
    bool is_change;
    bool has_begun;
    bool is_late;
    bool is_for_a_person;
    bool is_quiet;
    bool is_always_quiet;
    uint8_t goes_no_more;
} stopped_words_case;

void stopped_words_put_step(posting_view_buf *buf, const stopped_words_case *item);

#endif
