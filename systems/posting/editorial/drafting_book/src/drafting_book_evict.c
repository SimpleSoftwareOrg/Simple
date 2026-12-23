#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/drafting_book/src/drafting_book_internal.h"

static bool drafting_post_holds_event(const drafting_post *post) {
    if (post->used == 0) return false;
    return post->state == EDITORIAL_POST_DRAFT || post->state == EDITORIAL_POST_APPROVED_STATE ||
           post->state == EDITORIAL_POST_SCHEDULED_STATE;
}

static bool drafting_event_is_held(const drafting_state *state, const uint8_t event_id[CALENDAR_ID_BYTES]) {
    for (size_t index = 0; index < DRAFTING_POSTS_CAP; index++) {
        const drafting_post *post = &state->posts[index];
        if (drafting_post_holds_event(post) && memcmp(post->event_id, event_id, CALENDAR_ID_BYTES) == 0) return true;
    }
    return false;
}

static bool drafting_event_has_ended(const drafting_event *event, int64_t now_utc) {
    if (event->used == 0) return false;
    return event->has_core == 0 || event->core.end_utc < now_utc;
}

static bool drafting_ended_before(const drafting_event *left, const drafting_event *right) {
    if (left->has_core != right->has_core) return left->has_core == 0;
    if (left->has_core != 0 && left->core.end_utc != right->core.end_utc) return left->core.end_utc < right->core.end_utc;
    return memcmp(left->event_id, right->event_id, CALENDAR_ID_BYTES) < 0;
}

static drafting_slot drafting_find_earliest_ended(const drafting_state *state, bool held, bool with_coreless) {
    int64_t now_utc = posting_event_times_now(&state->times);
    drafting_slot oldest = {0, false};
    for (size_t index = 0; index < DRAFTING_EVENTS_CAP; index++) {
        const drafting_event *event = &state->events[index];
        if (!drafting_event_has_ended(event, now_utc)) continue;
        if (event->has_core == 0 && !with_coreless) continue;
        if (oldest.found && !drafting_ended_before(event, &state->events[oldest.index])) continue;
        if (drafting_event_is_held(state, event->event_id) != held) continue;
        oldest = (drafting_slot){index, true};
    }
    return oldest;
}

static bool drafting_outlives(const drafting_event *held, const posting_event_fact *fact) {
    return held->has_core != 0 && held->core.end_utc > fact->end_utc;
}

drafting_slot drafting_find_slot_to_free(const drafting_state *state, const posting_event_fact *fact) {
    posting_event_phase phase = posting_event_times_phase(&state->times, fact->event_id);
    bool late = posting_event_times_is_late(&state->times, fact->time_us);
    drafting_slot none = {0, false};
    drafting_slot slot;
    slot = drafting_find_earliest_ended(state, false, !late);
    if (!slot.found) slot = drafting_find_earliest_ended(state, true, !late);
    if (slot.found && phase == POSTING_EVENT_ENDED && drafting_outlives(&state->events[slot.index], fact)) return none;
    if (!slot.found && late && phase == POSTING_EVENT_UPCOMING) slot = drafting_find_earliest_ended(state, false, true);
    return slot;
}
