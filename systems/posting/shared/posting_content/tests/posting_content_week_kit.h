#ifndef SYSTEMS_POSTING_SHARED_POSTING_CONTENT_TESTS_POSTING_CONTENT_WEEK_KIT_H
#define SYSTEMS_POSTING_SHARED_POSTING_CONTENT_TESTS_POSTING_CONTENT_WEEK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    POSTING_CONTENT_WEEK_KIT_MAX_EVENTS = 90,
    POSTING_CONTENT_WEEK_KIT_SEATS_LEFT = 64,
    POSTING_CONTENT_WEEK_KIT_FILLER = 1000,
    POSTING_CONTENT_WEEK_KIT_FILLER_DAYS = 360,
    POSTING_CONTENT_WEEK_KIT_ACTIONS = 4,
    POSTING_CONTENT_WEEK_KIT_MAX_FACTS = 450,
    POSTING_CONTENT_WEEK_KIT_NAME_BYTES = 24,
    POSTING_CONTENT_WEEK_KIT_LATE_PLACES = 6,
    POSTING_CONTENT_WEEK_KIT_START_UTC = 1800230400,
    POSTING_CONTENT_WEEK_KIT_INITIAL_UTC = 1800165600,
    POSTING_CONTENT_WEEK_KIT_FIRST_UTC = 1800187200,
    POSTING_CONTENT_WEEK_KIT_POST_START = 1800273600,
    POSTING_CONTENT_WEEK_KIT_STEP_SECONDS = 900,
    POSTING_CONTENT_WEEK_KIT_DAY_SECONDS = 86400,
    POSTING_CONTENT_WEEK_KIT_HOUR_SECONDS = 3600,
    POSTING_CONTENT_WEEK_KIT_NAME_COUNT = 2
};

typedef enum posting_content_week_action {
    POSTING_CONTENT_WEEK_KIT_NEW_EVENT = 0,
    POSTING_CONTENT_WEEK_KIT_MOVED = 1,
    POSTING_CONTENT_WEEK_KIT_LONGER = 2,
    POSTING_CONTENT_WEEK_KIT_RENAMED = 3,
    POSTING_CONTENT_WEEK_KIT_CANCELLED = 4,
    POSTING_CONTENT_WEEK_KIT_ON_AGAIN = 5,
    POSTING_CONTENT_WEEK_KIT_HIDDEN = 6,
    POSTING_CONTENT_WEEK_KIT_REMOVED = 7
} posting_content_week_action;

typedef struct posting_content_week_fact {
    uint64_t source_seq;
    int64_t time_utc;
    int64_t start_utc;
    int64_t end_utc;
    uint32_t event_number;
    uint8_t action;
    uint8_t status;
    uint8_t name_len;
    uint8_t reserved;
    char name[POSTING_CONTENT_WEEK_KIT_NAME_BYTES];
} posting_content_week_fact;

typedef struct posting_content_week_calendar {
    posting_content_week_fact facts[POSTING_CONTENT_WEEK_KIT_MAX_FACTS];
    uint32_t delivery[POSTING_CONTENT_WEEK_KIT_MAX_FACTS];
    uint32_t fact_count;
    uint32_t event_count;
} posting_content_week_calendar;

typedef struct posting_content_week_model_event {
    uint64_t core_seq;
    uint64_t name_seq;
    uint64_t removal_seq;
    int64_t start_utc;
    int64_t end_utc;
    uint8_t status;
    uint8_t name_len;
    uint8_t reserved[6];
    char name[POSTING_CONTENT_WEEK_KIT_NAME_BYTES];
} posting_content_week_model_event;

typedef struct posting_content_week_view {
    int64_t start_utc;
    int64_t end_utc;
    uint8_t there;
    uint8_t status;
    uint8_t name_len;
    uint8_t reserved[5];
    char name[POSTING_CONTENT_WEEK_KIT_NAME_BYTES];
} posting_content_week_view;

typedef struct posting_content_week_memory {
    uint8_t used;
    uint8_t reserved[7];
    posting_content_week_view seen;
} posting_content_week_memory;

typedef struct posting_content_week_model {
    posting_content_week_model_event events[POSTING_CONTENT_WEEK_KIT_MAX_EVENTS];
    posting_content_week_memory remembered[POSTING_CONTENT_WEEK_KIT_MAX_EVENTS];
    int64_t now_utc;
    uint32_t event_count;
    uint32_t remembered_count;
} posting_content_week_model;

__attribute__((warn_unused_result)) uint32_t posting_content_week_below(uint32_t *random_state, uint32_t bound);
void posting_content_week_event_id(uint32_t number, uint8_t out[CALENDAR_ID_BYTES]);
void posting_content_week_build(posting_content_week_calendar *calendar, uint32_t events, bool late, uint32_t seed);
void posting_content_week_tick(posting_content_state *state, int64_t time_utc);
void posting_content_week_leave_seats(posting_content_state *state);
void posting_content_week_tell(posting_content_state *state, const posting_content_week_fact *fact);
void posting_content_week_night_tell_names(posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                     const uint8_t event_ids[EDITORIAL_POST_NAMES_ID_BYTES], uint8_t count);
void posting_content_week_model_open(posting_content_week_model *model, uint32_t events, int64_t now_utc);
void posting_content_week_model_apply(posting_content_week_model *model, const posting_content_week_fact *fact);
void posting_content_week_model_remember(posting_content_week_model *model, int64_t post_start_utc);
void posting_content_week_night_remember(posting_content_week_model *model, int64_t post_start_utc,
                                               const uint32_t *named, uint32_t named_count);
void posting_content_week_model_view_at(const posting_content_week_model *model, uint32_t event_number,
                                            posting_content_week_view *out);
__attribute__((warn_unused_result)) bool posting_content_week_views_same(const posting_content_week_view *left,
                                         const posting_content_week_view *right);
__attribute__((warn_unused_result)) bool posting_content_week_model_event_needs_hold(const posting_content_week_model *model, uint32_t event_number);
__attribute__((warn_unused_result)) bool posting_content_week_model_accepts_a_late_removal_of_a_lost_name(const posting_content_week_model *model,
                                                                          const posting_content_week_fact *fact,
                                                                          uint32_t event_number, bool book_lost_name);
__attribute__((warn_unused_result)) uint64_t posting_content_week_miss_code(uint32_t seed, uint32_t position, uint32_t event_number);

#endif
