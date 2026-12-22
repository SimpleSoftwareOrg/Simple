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

static bool pc_ended_before(const posting_content_event *left, const posting_content_event *right) {
    if (left->has_core != right->has_core) return left->has_core == 0;
    if (left->has_core != 0 && left->end_utc != right->end_utc) return left->end_utc < right->end_utc;
    return memcmp(left->event_id, right->event_id, CALENDAR_ID_BYTES) < 0;
}

static uint32_t pc_earliest_ended(const posting_content_state *state, bool pinned, bool with_coreless) {
    int64_t now_utc = posting_event_times_now(&state->times);
    uint32_t best = PC_NO_SLOT;
    for (uint32_t idx = 0; idx < POSTING_CONTENT_EVENTS_CAP; idx++) {
        const posting_content_event *item = &state->events[idx];
        if (item->has_core != 0 ? item->end_utc >= now_utc : !with_coreless) continue;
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

static uint32_t pc_slot_to_free(const posting_content_state *state, const posting_event_fact *fact) {
    posting_event_phase phase = posting_event_times_phase(&state->times, fact->event_id);
    bool late = posting_event_times_is_late(&state->times, fact->time_us);
    uint32_t slot;
    if (phase == POSTING_EVENT_ENDED && fact->kind != POSTING_EVENT_CORE) return PC_NO_SLOT;
    slot = pc_earliest_ended(state, false, !late);
    if (slot == PC_NO_SLOT) slot = pc_earliest_ended(state, true, !late);
    if (slot != PC_NO_SLOT) {
        const posting_content_event *item = &state->events[slot];
        return phase == POSTING_EVENT_ENDED && item->has_core != 0 && item->end_utc > fact->end_utc ? PC_NO_SLOT : slot;
    }
    if (phase != POSTING_EVENT_UPCOMING) return PC_NO_SLOT;
    return late ? pc_earliest_ended(state, false, true) : pc_oldest_arrival(state);
}

uint32_t pc_alloc_event(posting_content_state *state, const posting_event_fact *fact) {
    bool ended = posting_event_times_phase(&state->times, fact->event_id) == POSTING_EVENT_ENDED;
    bool late = posting_event_times_is_late(&state->times, fact->time_us);
    uint32_t slot = pc_find_event(state, fact->event_id);
    if (slot != PC_NO_SLOT) return slot;
    for (uint32_t idx = 0; idx < POSTING_CONTENT_EVENTS_CAP; idx++) {
        if (state->events[idx].used == 0 && !(ended && fact->kind != POSTING_EVENT_CORE)) return idx;
    }
    slot = pc_slot_to_free(state, fact);
    if (slot == PC_NO_SLOT && !(late && ended) && state->events_dropped < UINT32_MAX) state->events_dropped++;
    return slot;
}
