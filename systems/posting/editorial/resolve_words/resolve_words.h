#ifndef SYSTEMS_POSTING_EDITORIAL_RESOLVE_WORDS_RESOLVE_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_RESOLVE_WORDS_RESOLVE_WORDS_H

#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/posting_when/posting_when.h"

enum { RESOLVE_WORDS_TEXT_MAX = 80 };

typedef enum resolve_words_no {
    RESOLVE_WORDS_NO_CLEAR = 0,
    RESOLVE_WORDS_NO_LOOKING = 1,
    RESOLVE_WORDS_NO_ARGS = 2,
    RESOLVE_WORDS_NO_NUMBER = 3,
    RESOLVE_WORDS_NO_OTHER_NUMBER = 4,
    RESOLVE_WORDS_NO_TAKEN = 5,
    RESOLVE_WORDS_NO_WITHDRAWN = 6,
    RESOLVE_WORDS_NO_NEWER = 7,
    RESOLVE_WORDS_NO_EDIT_AGAIN = 8,
    RESOLVE_WORDS_NO_DESK_AGAIN = 9,
    RESOLVE_WORDS_NO_CLOCK = 10,
    RESOLVE_WORDS_NO_FEED_NUMBER = 11,
    RESOLVE_WORDS_NO_BUSINESS_NUMBER = 12,
    RESOLVE_WORDS_NO_ELSEWHERE = 13,
    RESOLVE_WORDS_NO_COMPARE = 14,
    RESOLVE_WORDS_NO_KNOWN = 15,
    RESOLVE_WORDS_NO_REFUSED = 16,
    RESOLVE_WORDS_NO_MAX = 16
} resolve_words_no;

typedef struct resolve_words_case {
    const uint8_t *pub_id;
    posting_when_place place;
    posting_when_moment due;
    core_str_t text;
    core_str_t number;
    int64_t now_utc;
    uint8_t is_edit;
    uint8_t is_newer;
    uint8_t is_withdrawn;
    uint8_t can_edit;
    uint8_t can_delete;
    uint8_t is_moved;
    uint8_t is_refused;
    uint8_t is_changed;
} resolve_words_case;

typedef struct resolve_words_deletion {
    core_str_t number;
    core_str_t url;
    uint8_t is_running;
    uint8_t is_asked;
    uint8_t is_moved;
    uint8_t is_left;
    uint8_t is_closed;
} resolve_words_deletion;

void resolve_words_settle(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
void resolve_words_blocked(posting_view_buf *buf, const char *lead, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
void resolve_words_change_lost(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
void resolve_words_deletion_lost(posting_view_buf *buf);
void resolve_words_put_deletion(posting_view_buf *buf, const resolve_words_deletion *told);
void resolve_words_look(posting_view_buf *buf, const resolve_words_case *item);
void resolve_words_ask(posting_view_buf *buf, const resolve_words_case *item);
void resolve_words_online(posting_view_buf *buf, const resolve_words_case *item);
void resolve_words_again(posting_view_buf *buf, const resolve_words_case *item);
void resolve_words_left(posting_view_buf *buf, const resolve_words_case *item);
void resolve_words_close_first(posting_view_buf *buf);
void resolve_words_give_up(posting_view_buf *buf);
void resolve_words_refuse(posting_view_buf *buf, resolve_words_no why);

#endif
