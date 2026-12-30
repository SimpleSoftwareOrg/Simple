#ifndef SYSTEMS_POSTING_EDITORIAL_WEEK_BATCH_WEEK_BATCH_H
#define SYSTEMS_POSTING_EDITORIAL_WEEK_BATCH_WEEK_BATCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    WEEK_BATCH_CAP = 2048,
    WEEK_BATCH_RECORD_BYTES = 8,
    WEEK_BATCH_STATE_BYTES = 16400,
    WEEK_BATCH_EMIT_MAX = 16,
    WEEK_BATCH_NO_RECORD = 0xFFFF,
    WEEK_BATCH_LATE_MAX_S = 3600,
    WEEK_BATCH_LOOK_BACK_S = 86400
};

enum {
    WEEK_BATCH_OUTLOOK_NONE = 0,
    WEEK_BATCH_OUTLOOK_HELD = 1,
    WEEK_BATCH_OUTLOOK_PLANNED = 2,
    WEEK_BATCH_OUTLOOK_NO_TIME = 3
};

typedef struct week_batch_record {
    int32_t week_day;
    uint8_t channel;
    uint8_t incomplete;
    uint8_t released;
    uint8_t reserved;
} week_batch_record;

typedef struct week_batch_state {
    week_batch_record records[WEEK_BATCH_CAP];
    uint32_t count;
    uint32_t unapplied;
    uint32_t wake_s;
    uint32_t reserved;
} week_batch_state;

typedef struct week_batch_query {
    const posts_state *posts;
    const rules_state *rules;
    const week_batch_state *batch;
    const posting_content_state *content;
    const uint8_t *post_id;
} week_batch_query;

typedef struct week_batch_counts {
    uint16_t approved;
    uint16_t total;
    uint16_t blocking;
    uint16_t reserved;
} week_batch_counts;

typedef struct week_batch_approvals {
    const uint8_t (*post_ids)[EDITORIAL_ID_BYTES];
    rules_state *room;
    int64_t now_us;
    uint32_t count;
    uint32_t reserved;
} week_batch_approvals;

typedef struct week_batch_outlook {
    int64_t due_utc;
    int64_t latest_utc;
    int64_t whole_utc;
    week_batch_counts counts;
    uint8_t kind;
    uint8_t reserved[7];
} week_batch_outlook;

typedef enum week_batch_out {
    WEEK_BATCH_OUT_NOT = 0,
    WEEK_BATCH_OUT_NO_TIME = 1,
    WEEK_BATCH_OUT_SOONER = 2
} week_batch_out;

typedef struct week_batch_turn {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    int64_t wanted_utc;
    int32_t shown_day;
    int32_t week_day;
    uint8_t listed;
    uint8_t has_time;
    uint8_t is_moved;
    uint8_t out;
} week_batch_turn;

typedef struct week_batch_turns {
    week_batch_turn *turns;
    uint8_t (*post_ids)[EDITORIAL_ID_BYTES];
    uint32_t count;
    uint8_t reserved[4];
} week_batch_turns;

_Static_assert(sizeof(week_batch_record) == WEEK_BATCH_RECORD_BYTES, "week_batch_record is 8 bytes");
_Static_assert(sizeof(week_batch_state) == WEEK_BATCH_STATE_BYTES, "week_batch_state is 16400 bytes");
_Static_assert(sizeof(week_batch_counts) == 8, "week_batch_counts is 8 bytes");
_Static_assert(WEEK_BATCH_STATE_BYTES <= EV_MAX_STATE_BYTES, "week_batch_state fits EV_MAX_STATE_BYTES");

extern const ev_module week_batch_module;

void week_batch_init(week_batch_state *state);
__attribute__((warn_unused_result)) bool week_batch_fold(week_batch_state *state, const ev_head *head, const void *payload);
__attribute__((warn_unused_result)) uint32_t week_batch_count(const week_batch_state *state);
__attribute__((warn_unused_result)) uint32_t week_batch_unapplied(const week_batch_state *state);
__attribute__((warn_unused_result)) bool week_batch_is_released(const week_batch_state *state, uint8_t channel, int32_t week_day);
__attribute__((warn_unused_result)) const week_batch_record *week_batch_find_record(const week_batch_state *state, uint8_t channel, int32_t week_day);
__attribute__((warn_unused_result)) bool week_batch_post_held(const week_batch_query *query, week_batch_counts *out);
__attribute__((warn_unused_result)) const posts_entry *week_batch_missing_beside(const week_batch_query *query);
__attribute__((warn_unused_result)) bool week_batch_group_counts(const week_batch_query *query, uint8_t channel, int32_t week_day, week_batch_counts *out);
void week_batch_take_turns(const week_batch_query *query, const week_batch_approvals *approvals, const week_batch_turns *asked);
void week_batch_outlook_of(const week_batch_query *query, const week_batch_approvals *approvals,
                           week_batch_outlook *answer);
__attribute__((warn_unused_result)) bool week_batch_waits(const week_batch_query *query, int64_t now_us, int64_t *out_latest_utc);

#endif
