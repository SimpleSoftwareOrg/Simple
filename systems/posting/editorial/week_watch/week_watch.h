#ifndef SYSTEMS_POSTING_EDITORIAL_WEEK_WATCH_WEEK_WATCH_H
#define SYSTEMS_POSTING_EDITORIAL_WEEK_WATCH_WEEK_WATCH_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/shared/post_nights/post_nights_fold.h"
#include "systems/posting/shared/posting_event_times/posting_event_times.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"


enum {
    WEEK_WATCH_EVENTS = POSTING_EVENT_SEATS,
    WEEK_WATCH_POSTS = 32,
    WEEK_WATCH_GONE = 64,
    WEEK_WATCH_SEEN = 16,
    WEEK_WATCH_MARKED = WEEK_WATCH_SEEN + POST_NIGHTS_MOST,
    WEEK_WATCH_ID_BYTES = 16,
    WEEK_WATCH_HASH_BYTES = 32,
    WEEK_WATCH_NAME_MAX = 56,
    WEEK_WATCH_DAYS = 7,
    WEEK_WATCH_PUBLISHED = 1,
    WEEK_WATCH_COMPLETED = 2,
    WEEK_WATCH_CANCELLED = 3
};

typedef enum week_watch_kind {
    WEEK_WATCH_SAME = 0,
    WEEK_WATCH_MOVED = 1,
    WEEK_WATCH_CALLED_OFF = 2,
    WEEK_WATCH_REMOVED = 3,
    WEEK_WATCH_RENAMED = 4,
    WEEK_WATCH_NEW = 5,
    WEEK_WATCH_NOT_PUBLIC = 6,
    WEEK_WATCH_CALLED_ON = 7,
    WEEK_WATCH_UNWATCHED = 8
} week_watch_kind;

typedef enum week_watch_newest {
    WEEK_WATCH_NEWEST_WAITS = 0,
    WEEK_WATCH_NEWEST_ONLINE = 1,
    WEEK_WATCH_NEWEST_HELD = 2
} week_watch_newest;

typedef struct week_watch_event {
    uint8_t event_id[WEEK_WATCH_ID_BYTES];
    int64_t start_utc;
    int64_t end_utc;
    uint8_t status;
    uint8_t brand;
    uint8_t has_core;
    uint8_t reserved;
    uint32_t name_len;
    char name[WEEK_WATCH_NAME_MAX];
} week_watch_event;

typedef struct week_watch_mark {
    week_watch_event seen[WEEK_WATCH_MARKED];
    uint8_t count;
    uint8_t cut;
    uint8_t set;
    uint8_t reserved[5];
} week_watch_mark;

typedef struct week_watch_post {
    uint8_t post_id[WEEK_WATCH_ID_BYTES];
    uint8_t text_hash[WEEK_WATCH_HASH_BYTES];
    uint8_t edit_pub[WEEK_WATCH_ID_BYTES];
    int64_t start_utc;
    uint32_t revision;
    uint8_t used;
    uint8_t brand;
    uint8_t channel;
    uint8_t newest;
    week_watch_mark written;
    week_watch_mark sent;
    week_watch_mark online;
} week_watch_post;

typedef struct week_watch_left_out {
    uint8_t post_id[WEEK_WATCH_ID_BYTES];
    int64_t start_utc;
    uint8_t used;
    uint8_t reserved[7];
} week_watch_left_out;

typedef struct week_watch_state {
    posting_zone_setting zone;
    week_watch_event events[WEEK_WATCH_EVENTS];
    week_watch_post posts[WEEK_WATCH_POSTS];
    week_watch_left_out left_out[WEEK_WATCH_POSTS];
    uint8_t gone[WEEK_WATCH_GONE][WEEK_WATCH_ID_BYTES];
    uint32_t events_lost;
    uint32_t next_gone;
    posting_event_times times;
    post_nights_book names;
} week_watch_state;

typedef struct week_watch_change {
    const week_watch_event *before;
    const week_watch_event *after;
    week_watch_kind kind;
} week_watch_change;

typedef struct week_watch_since {
    const week_watch_post *post;
    const week_watch_mark *mark;
    int64_t now_utc;
} week_watch_since;

typedef struct week_watch_walk {
    const week_watch_state *state;
    const week_watch_since *since;
    uint32_t place;
} week_watch_walk;

typedef struct week_watch_sum_room {
    week_watch_change changes[WEEK_WATCH_MARKED + WEEK_WATCH_EVENTS];
    uint8_t sum[WEEK_WATCH_HASH_BYTES];
} week_watch_sum_room;

typedef struct week_watch_written {
    const uint8_t *post_id;
    const uint8_t *text_hash;
    int64_t start_utc;
    uint32_t revision;
    uint8_t brand;
    uint8_t channel;
} week_watch_written;

void week_watch_zone(week_watch_state *state, const posting_zone_setting *zone);
void week_watch_event_core(week_watch_state *state, const posting_event_fact *fact, const week_watch_event *core);
void week_watch_event_name(week_watch_state *state, const posting_event_fact *fact, const char *name, uint32_t len);
void week_watch_event_removed(week_watch_state *state, const posting_event_fact *fact);

void week_watch_names(week_watch_state *state, const post_nights_fact *fact);
void week_watch_text(week_watch_state *state, const week_watch_written *written);
void week_watch_approved(week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES]);
__attribute__((warn_unused_result)) bool week_watch_held(week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES]);
void week_watch_online(week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES],
                       const uint8_t pub_id[WEEK_WATCH_ID_BYTES]);
void week_watch_editing(week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES],
                        const uint8_t pub_id[WEEK_WATCH_ID_BYTES]);
__attribute__((warn_unused_result)) const uint8_t *week_watch_edited(week_watch_state *state, const uint8_t pub_id[WEEK_WATCH_ID_BYTES]);
__attribute__((warn_unused_result)) bool week_watch_expire(week_watch_state *state, int64_t now_utc, uint8_t post_id[WEEK_WATCH_ID_BYTES]);
__attribute__((warn_unused_result)) bool week_watch_full(const week_watch_state *state, int64_t now_utc);
__attribute__((warn_unused_result)) bool week_watch_is_left_out(const week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t week_watch_left_out_count(const week_watch_state *state, uint8_t first_post_id[WEEK_WATCH_ID_BYTES]);
void week_watch_withdrawn(week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES]);
void week_watch_drop(week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES]);
__attribute__((warn_unused_result)) bool week_watch_rejected(week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES]);
__attribute__((warn_unused_result)) const week_watch_post *week_watch_find(const week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES]);

__attribute__((warn_unused_result)) bool week_watch_changed_after_yes(const week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES],
                                                                      int64_t now_utc);

__attribute__((warn_unused_result)) const week_watch_mark *week_watch_row_mark(const week_watch_post *post);
__attribute__((warn_unused_result)) const week_watch_mark *week_watch_sheet_mark(const week_watch_post *post);
__attribute__((warn_unused_result)) bool week_watch_sheet_sum(const week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES], int64_t now_utc,
                                                              week_watch_sum_room *room);
__attribute__((warn_unused_result)) bool week_watch_next(week_watch_walk *walk, week_watch_change *change);
__attribute__((warn_unused_result)) uint32_t week_watch_changes(const week_watch_state *state, const week_watch_since *since, week_watch_change *out,
                                                                uint32_t cap);

#endif
