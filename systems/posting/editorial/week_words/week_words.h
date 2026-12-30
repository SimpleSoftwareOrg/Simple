#ifndef SYSTEMS_POSTING_EDITORIAL_WEEK_WORDS_WEEK_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_WEEK_WORDS_WEEK_WORDS_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/week_watch/week_watch.h"

enum { WEEK_WORDS_NIGHT_BYTES = 128 };

typedef struct week_words_ask {
    const uint8_t *post_id;
    int64_t now_utc;
    int64_t start_utc;
    int64_t due_utc;
    const char *lead;
    core_str_t text;
} week_words_ask;

__attribute__((warn_unused_result)) bool week_words_put(posting_view_buf *buf, const week_watch_state *week, const week_words_ask *ask);
void week_words_write(posting_view_buf *buf, const week_watch_state *week, const week_words_ask *ask);
void week_words_put_night(posting_view_buf *buf, const week_watch_state *week, const uint8_t *post_id, const uint8_t *event_id);
void week_words_put_left_out(posting_view_buf *buf, const week_watch_state *week);

#endif
