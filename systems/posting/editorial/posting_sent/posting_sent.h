#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_SENT_POSTING_SENT_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_SENT_POSTING_SENT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/post_known/post_known.h"

enum {
    POSTING_SENT_MAP_SLOTS = 4096,
    POSTING_SENT_MARK_LIVE = 1,
    POSTING_SENT_MARK_ONLINE = 2,
    POSTING_SENT_MARK_TEXT = 4,
    POSTING_SENT_MARK_NAMED = 8
};

typedef struct posting_sent_room {
    uint16_t post_map[POSTING_SENT_MAP_SLOTS];
    uint8_t post_marks[POSTS_CAP];
    uint8_t pub_marks[PUBLICATIONS_CAP];
} posting_sent_room;

void posting_sent_fill(posting_sent_room *room, const post_known_books *books);
void posting_sent_note_open_plan(posting_sent_room *room, const posts_state *posts, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_sent_is_finished(const posting_sent_room *room, const posts_state *posts, uint32_t post_slot);
__attribute__((warn_unused_result)) bool posting_sent_pub_is_finished(const posting_sent_room *room, uint32_t pub_slot);

#endif
