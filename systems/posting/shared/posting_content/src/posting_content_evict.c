#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

static bool event_is_pinned(const posting_content_state *state, const uint8_t event_id[CALENDAR_ID_BYTES]) {
    for (uint32_t idx = 0; idx < POSTING_CONTENT_POSTS_CAP; idx++) {
        const posting_content_post *post = &state->posts[idx];
        if (post->used != 0 && memcmp(post->event_id, event_id, CALENDAR_ID_BYTES) == 0) return true;
    }
    return false;
}

static int64_t pc_fold_time_utc(const ev_head *head) {
    int64_t seconds = head->time_us / PC_MICROS_PER_SECOND;
    return head->time_us % PC_MICROS_PER_SECOND < 0 ? seconds - 1 : seconds;
}

static bool pc_ended_before(const posting_content_event *left, const posting_content_event *right) {
    if (left->has_core != right->has_core) return left->has_core == 0;
    if (left->has_core != 0 && left->end_utc != right->end_utc) return left->end_utc < right->end_utc;
    return memcmp(left->event_id, right->event_id, CALENDAR_ID_BYTES) < 0;
}

static uint32_t pc_earliest_ended(const posting_content_state *state, int64_t now_utc, bool pinned) {
    uint32_t best = PC_NO_SLOT;
    for (uint32_t idx = 0; idx < POSTING_CONTENT_EVENTS_CAP; idx++) {
        const posting_content_event *item = &state->events[idx];
        if (item->has_core != 0 && item->end_utc >= now_utc) continue;
        if (event_is_pinned(state, item->event_id) != pinned) continue;
        if (best == PC_NO_SLOT || pc_ended_before(item, &state->events[best])) best = idx;
    }
    return best;
}

static uint32_t pc_oldest_arrival(const posting_content_state *state) {
    uint32_t best = PC_NO_SLOT;
    for (uint32_t idx = 0; idx < POSTING_CONTENT_EVENTS_CAP; idx++) {
        const posting_content_event *item = &state->events[idx];
        if (event_is_pinned(state, item->event_id)) continue;
        if (best == PC_NO_SLOT || item->order < state->events[best].order) best = idx;
    }
    return best;
}

uint32_t pc_alloc_event(posting_content_state *state, const ev_head *head,
                        const uint8_t event_id[CALENDAR_ID_BYTES], const int64_t *end_utc) {
    int64_t now_utc = pc_fold_time_utc(head);
    uint32_t slot = pc_find_event(state, event_id);
    if (slot != PC_NO_SLOT) return slot;
    for (uint32_t idx = 0; idx < POSTING_CONTENT_EVENTS_CAP; idx++) {
        if (state->events[idx].used == 0) return idx;
    }
    slot = pc_earliest_ended(state, now_utc, false);
    if (slot == PC_NO_SLOT) slot = pc_earliest_ended(state, now_utc, true);
    if (slot == PC_NO_SLOT && end_utc != NULL && *end_utc >= now_utc) slot = pc_oldest_arrival(state);
    if (slot == PC_NO_SLOT && state->events_dropped < UINT32_MAX) state->events_dropped++;
    return slot;
}
