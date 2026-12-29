#ifndef SYSTEMS_POSTING_EDITORIAL_WEEK_BATCH_SRC_WEEK_BATCH_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_WEEK_BATCH_SRC_WEEK_BATCH_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/editorial/week_batch/week_batch.h"

enum { WEEK_BATCH_RELEASED_MAX = 16 };

typedef struct week_batch_post_facts {
    const uint8_t *post_id;
    uint32_t revision;
    uint8_t state;
    uint8_t reserved[3];
    int64_t approved_us;
} week_batch_post_facts;

typedef struct week_batch_override {
    uint8_t has_post;
    uint8_t post_state;
    uint8_t has_rule;
    uint8_t rule_channel;
    uint8_t rule_enabled;
    uint8_t is_whole_week;
    uint8_t whole_channel;
    uint8_t reserved;
    uint32_t revision;
    int64_t approved_us;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    const uint8_t (*approved_ids)[EDITORIAL_ID_BYTES];
    uint32_t approved_count;
    int32_t whole_week_day;
    const rules_state *whole_rules;
    const uint8_t *asked_id;
} week_batch_override;

typedef struct week_batch_scan_ctx {
    const posts_state *posts;
    const rules_state *rules;
    const posting_content_state *content;
    const week_batch_override *override;
} week_batch_scan_ctx;

typedef struct week_batch_group {
    uint8_t channel;
    uint8_t has_any;
    uint8_t reserved[2];
    int32_t week_day;
    int64_t earliest_start;
    uint16_t total;
    uint16_t approved;
    uint16_t blocking;
    uint16_t reserved2;
} week_batch_group;

typedef struct week_batch_wake_need {
    uint32_t seconds;
    uint8_t active;
    uint8_t data_time;
    uint8_t reserved[2];
} week_batch_wake_need;

typedef struct week_batch_plan {
    const week_batch_scan_ctx *scan;
    rules_state *room;
    int64_t now_utc;
    int64_t deadline_utc;
    int32_t last_day;
    int32_t booked_day;
    uint8_t channel;
    uint8_t at_deadline;
    uint8_t is_open;
    uint8_t reserved;
} week_batch_plan;

typedef struct week_batch_walk {
    week_batch_plan plan;
    const week_batch_state *batch;
    week_batch_wake_need *need;
    int64_t now_us;
    int32_t week_day;
    uint8_t channel;
    uint8_t is_released;
    uint8_t reserved[2];
} week_batch_walk;

typedef void (*week_batch_seen_fn)(void *context, const posts_entry *entry, int64_t due_utc);

typedef struct week_batch_eval {
    week_batch_scan_ctx scan;
    const week_batch_state *batch;
    const ev_head *head;
    const clock_tick *tick;
    ev_out *out;
    rules_state *room;
    int64_t now_utc;
    int64_t now_us;
    week_batch_wake_need need;
    uint8_t now_known;
    uint8_t reserved[3];
} week_batch_eval;

void week_batch_note_unapplied(week_batch_state *state);
__attribute__((warn_unused_result)) bool week_batch_time_utc(int64_t time_us, int64_t *out_utc);
__attribute__((warn_unused_result)) bool week_batch_rule_on(const rules_state *rules, const week_batch_override *override, uint8_t channel);
__attribute__((warn_unused_result)) uint8_t week_batch_effective_state(const week_batch_scan_ctx *scan, const posts_entry *entry);
__attribute__((warn_unused_result)) int64_t week_batch_effective_approved_us(const week_batch_override *override, const posts_entry *entry, int64_t now_us);
__attribute__((warn_unused_result)) bool week_batch_group_scan(const week_batch_scan_ctx *scan, uint8_t channel, int32_t week_day, week_batch_group *group);
__attribute__((warn_unused_result)) bool week_batch_entry_group(const week_batch_scan_ctx *scan, const posts_entry *entry, week_batch_group *group);
__attribute__((warn_unused_result)) bool week_batch_in_group(const week_batch_scan_ctx *scan, const week_batch_group *group, const posts_entry *entry);
void week_batch_plan_room(week_batch_plan *plan, uint8_t channel);
void week_batch_plan_week(week_batch_plan *plan, int32_t week_day);
void week_batch_walk_open(week_batch_walk *walk, uint8_t channel);
__attribute__((warn_unused_result)) bool week_batch_walk_next(week_batch_walk *walk, week_batch_group *group);
void week_batch_walk_book(week_batch_walk *walk, const week_batch_group *group, week_batch_seen_fn seen, void *context);
__attribute__((warn_unused_result)) bool week_batch_plan_due(week_batch_plan *plan, const posts_entry *entry, int64_t *out_due_utc);
__attribute__((warn_unused_result)) bool week_batch_deadline(const rules_state *rules, uint8_t channel, int64_t earliest_start, int64_t *out_deadline);
__attribute__((warn_unused_result)) uint32_t week_batch_wait_seconds(int64_t now_utc, int64_t target_utc);
void week_batch_note_wake(week_batch_wake_need *need, uint32_t seconds, bool data_time);
void week_batch_emit_wake(ev_out *out, const clock_tick *tick, const week_batch_state *state,
                          const week_batch_wake_need *need);
__attribute__((warn_unused_result)) bool week_batch_emit_released(ev_out *out, const editorial_week_batch_released *event);
__attribute__((warn_unused_result)) bool week_batch_emit_post_scheduled(ev_out *out, const editorial_post_scheduled *event);
void week_batch_run(week_batch_eval *eval);

__attribute__((warn_unused_result)) const posts_state *week_batch_read_posts(const ev_view *view);
__attribute__((warn_unused_result)) const rules_state *week_batch_read_rules(const ev_view *view);
__attribute__((warn_unused_result)) const week_batch_state *week_batch_read_state(const ev_view *view);
__attribute__((warn_unused_result)) const posting_content_state *week_batch_read_content(const ev_view *view);

void week_batch_state_on_released(void *state, const ev_head *head, const editorial_week_batch_released *event);
void week_batch_state_on_clock_tick(void *state, const ev_head *head, const clock_tick *event);
void week_batch_state_on_clock_wake(void *state, const ev_head *head, const clock_wake *event);

void week_batch_on_post_approved(const ev_view *view, const ev_head *head, const editorial_post_approved *event,
                                     ev_out *out);
void week_batch_on_post_stale(const ev_view *view, const ev_head *head, const editorial_post_stale *event,
                                  ev_out *out);
void week_batch_on_post_rejected(const ev_view *view, const ev_head *head, const editorial_post_rejected *event,
                                     ev_out *out);
void week_batch_on_post_withdrawn(const ev_view *view, const ev_head *head, const editorial_post_withdrawn *event,
                                      ev_out *out);
void week_batch_on_rule_set(const ev_view *view, const ev_head *head, const editorial_rule_week_batch *event,
                                ev_out *out);
void week_batch_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);

#endif
