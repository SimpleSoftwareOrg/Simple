#ifndef SYSTEMS_POSTING_SHARED_POST_WEEK_POST_WEEK_H
#define SYSTEMS_POSTING_SHARED_POST_WEEK_POST_WEEK_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/shared/post_nights/post_nights.h"
#include "systems/posting/shared/posting_book/posting_book.h"
#include "systems/posting/shared/posting_event_book/posting_event_book.h"
#include "systems/posting/shared/posting_event_times/posting_event_times.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

enum { POST_WEEK_DAYS = 7 };

typedef struct post_week_source {
    const posting_event_book_event *events;
    const posting_event_times *times;
    const post_nights_book *names;
    posting_zone_setting zone;
} post_week_source;

typedef struct post_week_named {
    const uint8_t *event_id;
    uint8_t why;
    uint8_t reserved[7];
} post_week_named;

typedef struct post_week_seen {
    int64_t start_utc;
    int64_t end_utc;
    uint8_t is_public;
    uint8_t is_cancelled;
    uint8_t name_len;
    uint8_t reserved[5];
    char name[POSTING_EVENT_BOOK_NAME_MAX];
} post_week_seen;

typedef struct post_week_change {
    posting_book_post *posts;
    post_week_seen before;
    int64_t now_utc;
    uint32_t slot;
    uint8_t reserved[4];
} post_week_change;

typedef struct post_week_night {
    posting_book_post *posts;
    const post_nights_book *names;
    const posting_event_book_event *events;
    const uint8_t *event_id;
    int64_t now_utc;
    uint8_t was_over;
    uint8_t reserved[7];
} post_week_night;

__attribute__((warn_unused_result)) posting_book_seats post_week_agreed(const post_week_source *source, const posting_book_post *post);
__attribute__((warn_unused_result)) bool post_week_is_followed(const post_week_source *source, const posting_book_post *post);
__attribute__((warn_unused_result)) post_week_named post_week_named_why(const post_week_source *source, const uint8_t post_id[POST_NIGHTS_ID_BYTES]);

__attribute__((warn_unused_result)) uint8_t post_week_use_of(const posting_book_post *post);
__attribute__((warn_unused_result)) post_week_seen post_week_told(int64_t start_utc, int64_t end_utc, uint8_t status);
__attribute__((warn_unused_result)) post_week_seen post_week_look(const posting_event_book_event *event);
void post_week_changed(const post_week_change *change, const posting_event_book_event *event);
void post_week_gone(const post_week_change *change);
void post_week_note_night(const post_week_night *night, const post_week_seen *after);
__attribute__((warn_unused_result)) bool post_week_was_over(const posting_event_times *times, const uint8_t event_id[POST_NIGHTS_ID_BYTES]);

#endif
