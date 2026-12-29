#ifndef SYSTEMS_POSTING_EDITORIAL_SCHEDULE_SRC_SCHEDULE_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_SCHEDULE_SRC_SCHEDULE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/schedule/schedule.h"

typedef struct schedule_slot_scan {
    int64_t earliest_utc;
    bool has_earliest;
    bool more_waiting;
    uint32_t scheduled_count;
} schedule_slot_scan;

__attribute__((warn_unused_result)) bool schedule_is_zero(const void *bytes, size_t count);
void schedule_bump(uint32_t *counter);
__attribute__((warn_unused_result)) uint32_t schedule_safe_post_count(const schedule_state *state);
__attribute__((warn_unused_result)) uint32_t schedule_safe_fired_count(const schedule_state *state);
__attribute__((warn_unused_result)) uint64_t schedule_utc_diff(int64_t later, int64_t earlier);
__attribute__((warn_unused_result)) int64_t schedule_time_us_to_utc(int64_t time_us);
__attribute__((warn_unused_result)) uint32_t schedule_clamp_wait(uint64_t diff_s);

__attribute__((warn_unused_result)) uint32_t schedule_find_post_slot(const schedule_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool schedule_insert_post_index(schedule_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t slot);
__attribute__((warn_unused_result)) uint32_t schedule_find_fired_slot(const schedule_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool schedule_insert_fired(schedule_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]);

__attribute__((warn_unused_result)) bool schedule_entry_waiting(const schedule_entry *entry);
void schedule_fill_missed(const schedule_entry *entry, schedule_missed_item *item);
__attribute__((warn_unused_result)) const schedule_entry *schedule_find_refused_late(const schedule_state *state, const posts_state *posts,
                                                                                     const editorial_pub_failed *event, int64_t now_utc);
typedef struct schedule_others {
    const publications_book *publications;
    const posts_state *posts;
} schedule_others;

void schedule_collect_begun(const schedule_state *state, const schedule_others *others, int64_t now_utc,
                            schedule_tick_result *result);
void schedule_scan_state(const schedule_state *state, int64_t now_utc, bool has_now, schedule_slot_scan *scan);
void schedule_build_wake(const schedule_slot_scan *scan, int64_t now_utc, bool has_now, schedule_wake *wake);
void schedule_mark_replaces(const schedule_wake *previous, schedule_wake *next);
void schedule_recompute_wake(schedule_state *state, int64_t now_utc, bool has_now, uint32_t from_s);

void schedule_state_on_post_approved(void *state, const ev_head *head, const editorial_post_approved *event);
void schedule_state_on_post_scheduled(void *state, const ev_head *head, const editorial_post_scheduled *event);
void schedule_state_on_post_stale(void *state, const ev_head *head, const editorial_post_stale *event);
void schedule_state_on_post_withdrawn(void *state, const ev_head *head, const editorial_post_withdrawn *event,
                                      ev_bytes tail);
void schedule_state_on_post_rejected(void *state, const ev_head *head, const editorial_post_rejected *event,
                                     ev_bytes tail);
void schedule_state_on_pub_due(void *state, const ev_head *head, const editorial_pub_due *event);
void schedule_state_on_pub_live(void *state, const ev_head *head, const editorial_pub_live *event);
void schedule_state_on_channel_set(void *state, const ev_head *head, const editorial_channel_set *event,
                                   ev_bytes tail);
void schedule_state_on_channel_desc(void *state, const ev_head *head, const editorial_channel_desc *event,
                                    ev_bytes tail);
void schedule_state_on_post_missed(void *state, const ev_head *head, const editorial_post_missed *event);
void schedule_state_on_missed_limit_set(void *state, const ev_head *head, const editorial_missed_limit_set *event);
void schedule_state_on_clock_tick(void *state, const ev_head *head, const clock_tick *event);
void schedule_state_on_clock_wake(void *state, const ev_head *head, const clock_wake *event);

__attribute__((warn_unused_result)) const schedule_state *schedule_read_schedule(const ev_view *view);
__attribute__((warn_unused_result)) const publications_book *schedule_read_publications(const ev_view *view);
__attribute__((warn_unused_result)) bool schedule_start_has_begun(const posts_state *posts, const schedule_entry *entry, int64_t now_utc);
__attribute__((warn_unused_result)) const posting_content_state *schedule_read_content(const ev_view *view);
__attribute__((warn_unused_result)) const posts_state *schedule_read_posts(const ev_view *view);
__attribute__((warn_unused_result)) const rules_state *schedule_read_rules(const ev_view *view);
__attribute__((warn_unused_result)) bool schedule_emit_post_scheduled(ev_out *out, const editorial_post_scheduled *event);
__attribute__((warn_unused_result)) bool schedule_emit_rejected(ev_out *out, const editorial_rejected *event);
__attribute__((warn_unused_result)) bool schedule_emit_pub_due(ev_out *out, const editorial_pub_due *event);
__attribute__((warn_unused_result)) bool schedule_emit_post_missed(ev_out *out, const editorial_post_missed *event);

void schedule_on_schedule_checked(const ev_view *view, const ev_head *head, const editorial_schedule_wanted *event,
                                  ev_out *out);
void schedule_on_pub_failed(const ev_view *view, const ev_head *head, const editorial_pub_failed *event, ev_out *out);
void schedule_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);

#endif
