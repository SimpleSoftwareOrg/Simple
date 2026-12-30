#ifndef SYSTEMS_POSTING_SHARED_POSTING_SEND_CHECK_POSTING_SEND_CHECK_H
#define SYSTEMS_POSTING_SHARED_POSTING_SEND_CHECK_POSTING_SEND_CHECK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/shared/post_nights/post_nights.h"
#include "systems/posting/shared/post_week/post_week.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_book/posting_book.h"
#include "systems/posting/shared/posting_book/posting_book_verdict.h"
#include "systems/posting/shared/posting_event_book/posting_event_book.h"
#include "systems/posting/shared/posting_event_times/posting_event_times.h"
#include "systems/posting/shared/posting_pictures/posting_pictures.h"
#include "systems/posting/shared/posting_route/posting_route.h"

enum { POSTING_SEND_ROUTE_ID_BUTTON = 8 };

enum {
    POSTING_CONTENT_STATUS_PUBLISHED = 1,
    POSTING_CONTENT_STATUS_COMPLETED = 2,
    POSTING_CONTENT_STATUS_CANCELLED = 3,
    POSTING_CONTENT_SERVICE_WITH_EVENT = 3
};

typedef struct posting_send_channel {
    uint8_t is_known;
    uint8_t service;
    uint8_t sends_event;
    uint8_t can_edit;
    uint8_t picture_min;
    uint8_t picture_max;
    uint8_t reserved[2];
} posting_send_channel;

typedef struct posting_send_facts {
    const posting_book_post *posts;
    const posting_book_pub *pubs;
    const posting_event_book_event *events;
    const posting_event_times *times;
    const post_nights_book *names;
    const posting_route_table *places;
    const posting_pictures_book *pictures;
    core_str_t image_base;
    posting_zone_setting zone;
    posting_route_counts counts;
    posting_send_channel channel;
} posting_send_facts;

typedef struct posting_content_pictures {
    uint8_t named;
    uint8_t ready;
} posting_content_pictures;

typedef struct posting_content_picture {
    const uint8_t *event_id;
    core_str_t stored;
    uint8_t channel;
    uint8_t reserved[7];
} posting_content_picture;

void posting_send_judge(const posting_send_facts *facts, const posting_book_post *post, posting_content_approval *dest);
__attribute__((warn_unused_result)) bool posting_send_glance(const posting_send_facts *facts, const posting_book_post *post, posting_content_approval *dest);
__attribute__((warn_unused_result)) bool posting_send_past_start(const posting_send_facts *facts, const posting_book_post *post,
                                                                 const posting_content_approval *found, int64_t due_utc);
__attribute__((warn_unused_result)) bool posting_send_waits_only_for(const posting_send_facts *facts, const posting_book_post *post,
                                                                     const posting_book_pub *pub);
__attribute__((warn_unused_result)) const uint8_t *posting_send_without_number(const posting_send_facts *facts, const posting_book_post *post);
__attribute__((warn_unused_result)) bool posting_content_stays_online(const posting_content_approval *found);
__attribute__((warn_unused_result)) bool posting_content_new_text_is_held(const posting_content_approval *found);
__attribute__((warn_unused_result)) bool posting_send_goes_bare(const posting_send_facts *facts, const posting_book_post *post);

__attribute__((warn_unused_result)) bool posting_send_take_approval(const posting_send_facts *facts, posting_book_post *post,
                                                                    const uint8_t hash[POSTING_BOOK_HASH_BYTES]);
void posting_send_drop_approval(const posting_send_facts *facts, posting_book_post *post, uint8_t new_state);
__attribute__((warn_unused_result)) bool posting_send_hash(const posting_send_facts *facts, const posting_book_post *post, posting_content_approval *dest);
void posting_send_keep_hash(const posting_send_facts *facts, posting_book_post *post);
void posting_send_note_sent(const posting_send_facts *facts, posting_book_pub *pub, bool again);
void posting_send_note_changes(const posting_send_facts *facts, posting_book_post *posts, int64_t time_us);

__attribute__((warn_unused_result)) bool posting_send_has_moved(const posting_send_facts *facts, const posting_book_post *post);
__attribute__((warn_unused_result)) bool posting_send_stands_here(const posting_send_facts *facts, const posting_book_post *post, const posting_book_pub *pub);
__attribute__((warn_unused_result)) bool posting_send_form_of(const posting_send_facts *facts, const posting_book_post *post, posting_route_form *dest);

__attribute__((warn_unused_result)) posting_pictures_list posting_send_pictures_of(const posting_send_facts *facts,
                                                                                   const uint8_t event_id[POSTING_BOOK_ID_BYTES]);
void posting_send_count_pictures(const posting_send_facts *facts, const posting_book_post *post, posting_content_pictures *dest);
__attribute__((warn_unused_result)) bool posting_send_picture_out(const posting_send_facts *facts, const posting_content_picture *picture,
                                                                  posting_route_address *dest);

#endif
