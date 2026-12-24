#ifndef SYSTEMS_POSTING_EDITORIAL_PUB_FOLLOW_BOOK_PUB_FOLLOW_BOOK_WRITE_H
#define SYSTEMS_POSTING_EDITORIAL_PUB_FOLLOW_BOOK_PUB_FOLLOW_BOOK_WRITE_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"

typedef struct pub_follow_mark_value {
    int64_t changed_us;
    uint8_t state;
} pub_follow_mark_value;

pub_follow_action *pub_follow_alloc_action(pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                           uint8_t channel);
void pub_follow_set_mark(pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel,
                         pub_follow_mark_value value);
void pub_follow_bump_dropped(pub_follow_state *state);
void pub_follow_give_up_deletion(pub_follow_action *item, uint8_t reason, int64_t time_us);
void pub_follow_leave_to_person(pub_follow_action *item, const editorial_pub_follow_alert *event, int64_t time_us);
void pub_follow_note_withdrawal(pub_follow_action *item, uint8_t reason);
void pub_follow_take_back(pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel, int64_t time_us);
void pub_follow_point_newer_at(pub_follow_state *state, const pub_follow_action *landed, core_str_t number);

#endif
