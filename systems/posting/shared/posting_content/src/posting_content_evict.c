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

static posting_event_seat pc_seat_at(const void *raw, uint32_t index) {
    const posting_content_state *state = raw;
    const posting_content_event *item = &state->events[index];
    return (posting_event_seat){.event_id = item->event_id, .end_utc = item->end_utc, .order = item->order, .has_core = item->has_core,
                                .is_pinned = event_is_pinned(state, item->event_id) ? 1u : 0u};
}

static uint32_t pc_unused_event(const posting_content_state *state) {
    for (uint32_t idx = 0; idx < POSTING_CONTENT_EVENTS_CAP; idx++) {
        if (state->events[idx].used == 0) return idx;
    }
    return PC_NO_SLOT;
}

uint32_t pc_alloc_event(posting_content_state *state, const posting_event_fact *fact) {
    posting_event_seats seats = {.state = state, .seat_at = pc_seat_at, .count = POSTING_CONTENT_EVENTS_CAP};
    bool ended = posting_event_times_phase(&state->times, fact->event_id) == POSTING_EVENT_ENDED;
    uint32_t slot = pc_find_event(state, fact->event_id);
    if (slot != PC_NO_SLOT) return slot;
    if (!ended || fact->kind == POSTING_EVENT_CORE) slot = pc_unused_event(state);
    if (slot != PC_NO_SLOT) return slot;
    slot = posting_event_seats_free(&state->times, &seats, fact);
    if (slot >= POSTING_CONTENT_EVENTS_CAP) slot = PC_NO_SLOT;
    ended = ended && posting_event_times_is_late(&state->times, fact->time_us);
    if (slot == PC_NO_SLOT && !ended && state->events_dropped < UINT32_MAX) state->events_dropped++;
    return slot;
}
