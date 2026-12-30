#ifndef SYSTEMS_POSTING_EDITORIAL_RESOLVE_WORDS_RESOLVE_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_RESOLVE_WORDS_RESOLVE_WORDS_H

#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/editorial/sent_words/sent_words.h"

enum {
    RESOLVE_WORDS_TEXT_MAX = 80,
    RESOLVE_WORDS_LOOKS_S = 1800,
};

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
    RESOLVE_WORDS_NO_ONLY_NUMBER = 17,
    RESOLVE_WORDS_NO_NEW_TEXT = 18,
    RESOLVE_WORDS_NO_WITHDRAWN_LIVE = 19,
    RESOLVE_WORDS_NO_TYPED = 20,
    RESOLVE_WORDS_NO_OPEN = 21,
    RESOLVE_WORDS_NO_WAITS = 22,
    RESOLVE_WORDS_NO_STILL_LIVE = 23,
    RESOLVE_WORDS_NO_UNSENT = 24,
    RESOLVE_WORDS_NO_LEAVING = 25,
    RESOLVE_WORDS_NO_MAX = 25
} resolve_words_no;

typedef enum resolve_words_next {
    RESOLVE_WORDS_NEXT_NONE = 0,
    RESOLVE_WORDS_NEXT_APPROVE = 1,
    RESOLVE_WORDS_NEXT_EDIT = 2
} resolve_words_next;

typedef struct resolve_words_case {
    const uint8_t *pub_id;
    posting_when_place place;
    posting_when_moment due;
    posting_when_moment place_changed;
    const sent_words_event *event;
    core_str_t text;
    core_str_t number;
    int64_t now_utc;
    uint32_t person;
    uint8_t is_edit;
    uint8_t is_newer;
    uint8_t is_withdrawn;
    uint8_t can_edit;
    uint8_t can_delete;
    uint8_t is_moved;
    uint8_t is_refused;
    uint8_t is_changed;
    uint8_t next;
    uint8_t is_typed;
    uint8_t may_edit;
    uint8_t is_begun;
    uint8_t is_by_hand;
    uint8_t is_old_out;
    uint8_t reserved[2];
    const posting_when_promise *promise;
} resolve_words_case;

typedef struct resolve_words_deletion {
    core_str_t number;
    core_str_t url;
    const uint8_t *gone_pub_id;
    const char *held_by;
    uint8_t is_paused;
    uint8_t is_disabled;
    uint8_t is_running;
    uint8_t is_asked;
    uint8_t is_moved;
    uint8_t is_left;
    uint8_t is_typed;
    uint8_t is_never;
    uint8_t is_stuck;
    uint8_t is_unknown;
} resolve_words_deletion;

typedef enum resolve_words_stay {
    RESOLVE_WORDS_STAY_LEFT = 0,
    RESOLVE_WORDS_STAY_LOST = 1,
    RESOLVE_WORDS_STAY_REFUSED = 2,
    RESOLVE_WORDS_STAY_NOT_FOUND = 3
} resolve_words_stay;

typedef struct resolve_words_old {
    const uint8_t *pub_id;
    core_str_t typed_number;
    resolve_words_stay why;
    uint8_t is_beside;
    uint8_t reserved[3];
} resolve_words_old;

void resolve_words_settle(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES], bool is_looking);
void resolve_words_blocked(posting_view_buf *buf, const char *lead, const uint8_t pub_id[EDITORIAL_ID_BYTES], bool is_looking);
void resolve_words_change_lost(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES], bool is_looking);
void resolve_words_deletion_lost(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
void resolve_words_put_deletion(posting_view_buf *buf, const resolve_words_deletion *told);
void resolve_words_typed_number_edit(posting_view_buf *buf, core_str_t number);
void resolve_words_typed_number_begun(posting_view_buf *buf, core_str_t number);
void resolve_words_typed_number_left(posting_view_buf *buf, core_str_t number);
void resolve_words_look(posting_view_buf *buf, const resolve_words_case *item);
void resolve_words_ask(posting_view_buf *buf, const resolve_words_case *item);
void resolve_words_ask_unsent(posting_view_buf *buf, const resolve_words_case *item);
void resolve_words_ask_number(posting_view_buf *buf, const resolve_words_case *item);
void resolve_words_online(posting_view_buf *buf, const resolve_words_case *item);
void resolve_words_again(posting_view_buf *buf, const resolve_words_case *item);
void resolve_words_left(posting_view_buf *buf, const resolve_words_case *item);
void resolve_words_gone(posting_view_buf *buf, const resolve_words_case *item);
void resolve_words_two_online(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES], core_str_t typed_number);
void resolve_words_old_gone(posting_view_buf *buf);
void resolve_words_stays(posting_view_buf *buf, const resolve_words_old *old);
void resolve_words_deleted(posting_view_buf *buf, bool new_text_waits);
void resolve_words_close_first(posting_view_buf *buf);
void resolve_words_give_up(posting_view_buf *buf);
void resolve_words_refuse(posting_view_buf *buf, resolve_words_no why);
void resolve_words_taken(posting_view_buf *buf, const uint8_t post_id[EDITORIAL_ID_BYTES], const posting_when_place *owner,
                         const posting_when_moment *start);
void resolve_words_typed_kept(posting_view_buf *buf, core_str_t number);
void resolve_words_missing_online(posting_view_buf *buf, const resolve_words_case *item);
void resolve_words_missing_look(posting_view_buf *buf, const resolve_words_case *item);
void resolve_words_missing_refuse(posting_view_buf *buf, const resolve_words_case *item);
void resolve_words_missing_closed(posting_view_buf *buf);
__attribute__((warn_unused_result)) bool resolve_words_missing_say(posting_view_buf *buf, const resolve_words_case *item, bool is_closed, bool is_look);

#endif
