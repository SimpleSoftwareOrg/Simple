#ifndef SYSTEMS_POSTING_EDITORIAL_DRAFTING_BOOK_DRAFTING_BOOK_FOLD_H
#define SYSTEMS_POSTING_EDITORIAL_DRAFTING_BOOK_DRAFTING_BOOK_FOLD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/drafting_book/drafting_book.h"

typedef struct drafting_slot {
    size_t index;
    bool found;
} drafting_slot;

void drafting_bump_unapplied(drafting_state *state);

__attribute__((warn_unused_result)) drafting_slot drafting_find_event_slot(const drafting_state *state, const uint8_t event_id[CALENDAR_ID_BYTES]);
void drafting_record_now(drafting_state *state, const ev_head *head);
__attribute__((warn_unused_result)) posting_event_fact drafting_stamp_fact(const ev_head *head, posting_event_fact fact);
__attribute__((warn_unused_result)) drafting_event *drafting_take_fact(drafting_state *data, const ev_head *head, posting_event_fact fact, bool valid);
__attribute__((warn_unused_result)) drafting_slot drafting_find_post_slot(const drafting_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) drafting_slot drafting_find_pub_slot(const drafting_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool drafting_post_has_live(const drafting_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t revision);

__attribute__((warn_unused_result)) bool drafting_route_matches_with(const drafting_state *state, const drafting_route *route,
                                                                     const drafting_event *event, const drafting_channel *override_channel);
__attribute__((warn_unused_result)) bool drafting_in_window(int64_t now_utc, int64_t start_utc, uint16_t window_days);
__attribute__((warn_unused_result)) bool drafting_waiting_window(int64_t now_utc, int64_t start_utc, uint16_t window_days);
__attribute__((warn_unused_result)) size_t drafting_ordered_events(const drafting_state *state, drafting_event_order out[DRAFTING_EVENTS_CAP]);
__attribute__((warn_unused_result)) bool drafting_post_matches_any_route(const drafting_state *state, const drafting_post *post,
                                                                         const drafting_route *override_route, const drafting_channel *override_channel);
__attribute__((warn_unused_result)) bool drafting_any_route_on(const drafting_state *state);
__attribute__((warn_unused_result)) uint32_t drafting_next_window_wait(const drafting_state *state, int64_t now_utc);
void drafting_keep_newer_kinds(drafting_state *data, drafting_event *event);

#endif
