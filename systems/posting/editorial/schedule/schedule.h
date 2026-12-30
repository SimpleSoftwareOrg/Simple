#ifndef SYSTEMS_POSTING_EDITORIAL_SCHEDULE_SCHEDULE_H
#define SYSTEMS_POSTING_EDITORIAL_SCHEDULE_SCHEDULE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"

enum {
    SCHEDULE_POSTS_CAP = 2048,
    SCHEDULE_FIRED_CAP = 4096,
    SCHEDULE_INDEX_SLOTS = 4096,
    SCHEDULE_FIRED_INDEX_SLOTS = 8192,
    SCHEDULE_DUE_BATCH_MAX = 16,
    SCHEDULE_MISSED_DEFAULT_S = POSTING_MISSED_DEFAULT_S,
    SCHEDULE_MISSED_MIN_S = POSTING_MISSED_MIN_S,
    SCHEDULE_MISSED_MAX_S = POSTING_MISSED_MAX_S,
    SCHEDULE_ENTRY_BYTES = 32,
    SCHEDULE_CHANNEL_BYTES = 8,
    SCHEDULE_WAKE_BYTES = 24,
    SCHEDULE_STATE_BYTES = 172232,
    SCHEDULE_NO_SLOT = 0xFFFF
};

enum { SCHEDULE_NOT_FIRED = 0, SCHEDULE_FIRED = 1, SCHEDULE_FIRED_AGAIN = 2, SCHEDULE_KEPT_BACK = 3 };

typedef struct schedule_entry {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    int64_t due_utc;
    uint32_t revision;
    uint8_t state;
    uint8_t channel;
    uint8_t fired;
    uint8_t missed;
} schedule_entry;

typedef struct schedule_channel {
    uint8_t mode_said;
    uint8_t reserved[7];
} schedule_channel;

typedef struct schedule_wake {
    int64_t due_utc;
    uint32_t after_s;
    uint32_t from_s;
    uint8_t active;
    uint8_t immediate;
    uint8_t replaces;
    uint8_t reserved[5];
} schedule_wake;

typedef struct schedule_state {
    schedule_entry entries[SCHEDULE_POSTS_CAP];
    uint8_t fired_ids[SCHEDULE_FIRED_CAP][EDITORIAL_ID_BYTES];
    uint16_t post_index[SCHEDULE_INDEX_SLOTS];
    uint16_t fired_index[SCHEDULE_FIRED_INDEX_SLOTS];
    schedule_channel channels[EDITORIAL_CHANNELS_MAX];
    schedule_wake wake;
    uint64_t planned_at[SCHEDULE_POSTS_CAP];
    int64_t earliest_due_utc;
    int64_t last_tick_utc;
    uint32_t post_count;
    uint32_t fired_count;
    uint32_t scheduled_count;
    uint32_t missed_limit_s;
    uint32_t missed_count;
    uint32_t unapplied;
    uint8_t has_due;
    uint8_t more_waiting;
    uint8_t has_tick;
    uint8_t wake_s_pending;
    uint32_t wake_s;
} schedule_state;

typedef struct schedule_sources {
    const schedule_state *state;
    const posting_content_state *content;
    const posts_state *posts;
    const rules_state *rules;
} schedule_sources;

typedef struct schedule_req {
    editorial_post_scheduled fact;
    uint8_t actor;
    uint8_t reserved[7];
} schedule_req;

typedef struct schedule_result {
    editorial_post_scheduled scheduled;
    editorial_rejected rejected;
    schedule_wake wake;
    bool accepted;
    uint8_t reserved[7];
} schedule_result;

typedef struct schedule_missed_item {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    int64_t due_utc;
    uint32_t revision;
    uint8_t channel;
    uint8_t reserved[3];
} schedule_missed_item;

typedef struct schedule_tick_result {
    editorial_pub_due due[SCHEDULE_DUE_BATCH_MAX];
    schedule_missed_item missed[SCHEDULE_DUE_BATCH_MAX];
    schedule_wake wake;
    uint32_t due_count;
    uint32_t missed_count;
    bool more_waiting;
    bool ignored;
    bool is_held;
    uint8_t reserved[5];
} schedule_tick_result;

_Static_assert(sizeof(schedule_entry) == SCHEDULE_ENTRY_BYTES, "schedule_entry is 32 bytes");
_Static_assert(sizeof(schedule_channel) == SCHEDULE_CHANNEL_BYTES, "schedule_channel is 8 bytes");
_Static_assert(sizeof(schedule_wake) == SCHEDULE_WAKE_BYTES, "schedule_wake is 24 bytes");
_Static_assert(sizeof(schedule_state) == SCHEDULE_STATE_BYTES, "schedule_state is 172232 bytes");
_Static_assert(SCHEDULE_STATE_BYTES <= EV_MAX_STATE_BYTES, "schedule_state fits EV_MAX_STATE_BYTES");
_Static_assert(SCHEDULE_INDEX_SLOTS >= 2 * SCHEDULE_POSTS_CAP, "post index stays at most half full");
_Static_assert(SCHEDULE_FIRED_INDEX_SLOTS >= 2 * SCHEDULE_FIRED_CAP, "fired index stays at most half full");
_Static_assert((SCHEDULE_INDEX_SLOTS & (SCHEDULE_INDEX_SLOTS - 1)) == 0, "post index is a power of two");
_Static_assert((SCHEDULE_FIRED_INDEX_SLOTS & (SCHEDULE_FIRED_INDEX_SLOTS - 1)) == 0,
               "fired index is a power of two");
_Static_assert(SCHEDULE_POSTS_CAP <= UINT16_MAX, "post slot fits uint16_t");
_Static_assert(SCHEDULE_FIRED_CAP <= UINT16_MAX, "fired slot fits uint16_t");

extern const ev_module schedule_module;

void schedule_init(schedule_state *state);
__attribute__((warn_unused_result)) bool schedule_set_missed_limit(schedule_state *state, uint32_t limit_s);
__attribute__((warn_unused_result)) uint32_t schedule_missed_limit(const schedule_state *state);

__attribute__((warn_unused_result)) bool schedule_fold(schedule_state *state, const ev_head *head, const void *payload);
void schedule_fold_tick(schedule_state *state, const ev_head *head, const clock_tick *tick);
void schedule_fold_wake(schedule_state *state, const clock_wake *wake);
__attribute__((warn_unused_result)) bool schedule_mark_missed(schedule_state *state, const schedule_missed_item *item);

__attribute__((warn_unused_result)) bool schedule_request(const schedule_state *state, const schedule_req *request, schedule_result *result);
__attribute__((warn_unused_result)) bool schedule_on_tick(const schedule_state *state, const ev_head *head, const clock_tick *tick,
                                                          schedule_tick_result *result);
__attribute__((warn_unused_result)) bool schedule_tick_with(const schedule_sources *sources, const ev_head *head, const clock_tick *tick,
                                                            schedule_tick_result *result);

__attribute__((warn_unused_result)) const schedule_entry *schedule_find(const schedule_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) uint64_t schedule_planned_at(const schedule_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool schedule_day_turned_quiet(const schedule_state *state, const rules_state *rules, const schedule_entry *entry,
                                                                   int64_t at_utc);
__attribute__((warn_unused_result)) bool schedule_due_utc(const schedule_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES], int64_t *out_due_utc);
__attribute__((warn_unused_result)) bool schedule_earliest_due(const schedule_state *state, int64_t *out_due_utc);
__attribute__((warn_unused_result)) bool schedule_want_wake(const schedule_state *state, schedule_wake *out_wake);
__attribute__((warn_unused_result)) bool schedule_more_waiting(const schedule_state *state);
__attribute__((warn_unused_result)) uint32_t schedule_scheduled_count(const schedule_state *state);
__attribute__((warn_unused_result)) uint32_t schedule_fired_count(const schedule_state *state);
__attribute__((warn_unused_result)) uint32_t schedule_missed_count(const schedule_state *state);
__attribute__((warn_unused_result)) uint32_t schedule_unapplied_count(const schedule_state *state);
__attribute__((warn_unused_result)) bool schedule_has_fired(const schedule_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) uint8_t schedule_channel_mode(const schedule_state *state, uint8_t channel);

#endif
