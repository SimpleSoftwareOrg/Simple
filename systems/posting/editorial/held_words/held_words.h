#ifndef SYSTEMS_POSTING_EDITORIAL_HELD_WORDS_HELD_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_HELD_WORDS_HELD_WORDS_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/shared/posting_content/posting_content.h"

typedef enum held_words_event {
    HELD_WORDS_EVENT_AHEAD = 0,
    HELD_WORDS_EVENT_BEGUN = 1,
    HELD_WORDS_EVENT_HIDDEN = 2,
    HELD_WORDS_EVENT_CLOSED = 3,
    HELD_WORDS_EVENTS = 4
} held_words_event;

typedef struct held_words_case {
    posting_out_text text;
    held_words_event event;
    uint8_t is_approved;
    uint8_t is_missed;
    uint8_t may_go_out;
    uint8_t is_asked;
    uint8_t stale_why;
    uint8_t reserved[3];
} held_words_case;

typedef enum held_words_row {
    HELD_WORDS_NOTHING = 0,
    HELD_WORDS_MUST_GO = 1,
    HELD_WORDS_LOOKS = 2,
    HELD_WORDS_BEGUN = 3,
    HELD_WORDS_AWAY_WAITS = 4,
    HELD_WORDS_AWAY = 5,
    HELD_WORDS_NOT_ARRIVED = 6,
    HELD_WORDS_REFUSED = 7,
    HELD_WORDS_CAME = 8,
    HELD_WORDS_NO_CHANGE = 9,
    HELD_WORDS_NO_WAY = 10,
    HELD_WORDS_TOO_LATE = 11,
    HELD_WORDS_HIDDEN = 12,
    HELD_WORDS_NO_ROOM = 13,
    HELD_WORDS_SEND_REFUSED = 14,
    HELD_WORDS_FREE = 15,
    HELD_WORDS_STALE_CHANGED = 16,
    HELD_WORDS_STALE_HIDDEN = 17,
    HELD_WORDS_STALE_BEGUN = 18,
    HELD_WORDS_STALE_PUBLIC = 19,
    HELD_WORDS_BY_A_PERSON = 20,
    HELD_WORDS_OLDER_PACK = 21,
    HELD_WORDS_ROWS = 22
} held_words_row;

typedef struct held_words_step {
    const char *reason;
    const char *action;
    const char *todo;
    uint8_t sends;
    uint8_t reserved[7];
} held_words_step;

__attribute__((warn_unused_result)) held_words_row held_words_row_of(const held_words_case *item);
__attribute__((warn_unused_result)) held_words_step held_words_step_of(held_words_row row);
__attribute__((warn_unused_result)) bool held_words_read(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                         held_words_case *item);
__attribute__((warn_unused_result)) held_words_row held_words_of_post(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]);
void held_words_say(posting_view_buf *buf, held_words_row row);
__attribute__((warn_unused_result)) bool held_words_refuse(posting_view_buf *buf, const posting_content_state *content,
                                                           const uint8_t post_id[EDITORIAL_ID_BYTES], const char *lead);

#endif
