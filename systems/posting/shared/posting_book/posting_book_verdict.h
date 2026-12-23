#ifndef SYSTEMS_POSTING_SHARED_POSTING_BOOK_POSTING_BOOK_VERDICT_H
#define SYSTEMS_POSTING_SHARED_POSTING_BOOK_POSTING_BOOK_VERDICT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_approval/posting_button.h"
#include "systems/posting/shared/posting_book/posting_book.h"
#include "systems/posting/shared/posting_route/posting_route.h"

enum {
    POSTING_CONTENT_EDIT_WITH_EVENT = 1,
    POSTING_CONTENT_EDIT_WITHOUT_EVENT = 2
};

enum {
    PC_FORM_OLD = 0,
    PC_FORM_SEND = 1,
    PC_FORM_EDIT = 2,
    PC_FORM_EDIT_WITHOUT_EVENT = 3
};

typedef struct posting_content_approval {
    int64_t written_start_utc;
    int64_t event_start_utc;
    uint32_t revision;
    uint8_t send_why;
    uint8_t edit_why;
    uint8_t event_why;
    uint8_t lost_why;
    uint8_t has_hash;
    uint8_t hash[POSTING_BOOK_HASH_BYTES];
    uint8_t around[POSTING_BOOK_AROUND_BYTES];
    posting_content_button approved;
    posting_content_button current;
    uint8_t for_edit;
    uint8_t button_known;
    uint8_t older_live;
    uint8_t is_live;
    uint8_t pictures_why;
    uint8_t picture_count;
    uint8_t picture_max;
    uint8_t earlier_why;
    uint8_t route_why;
    uint8_t marks;
    uint8_t approved_story;
    uint8_t approve_again;
    uint8_t edits_live;
    uint8_t can_edit;
    uint8_t live_picture;
    uint8_t place_moved;
    uint8_t without_number;
    uint8_t phase;
    uint8_t written_for_events;
    int64_t place_changed_us;
    posting_route_applied route;
    posting_route_subject subject;
} posting_content_approval;

uint8_t posting_book_edit_why(const posting_book_post *post, const posting_content_approval *found);
void posting_book_shown_hash(const posting_content_approval *found, uint8_t out[POSTING_BOOK_HASH_BYTES]);
int64_t posting_book_start_of(const posting_content_approval *found);
void posting_book_note_post(const posting_book_post *post, bool can_edit, posting_content_approval *dest);
posting_route_pictures posting_book_pictures_kind(const posting_book_post *post);
bool posting_book_waits_to_go(const posting_book_post *post);
bool posting_book_event_is_pinned(const posting_book_post *posts, const uint8_t event_id[POSTING_BOOK_ID_BYTES]);

#endif
