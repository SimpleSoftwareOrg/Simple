#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/drafting/src/drafting_internal.h"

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

static drafting_slot drafting_find_earliest_ended(const drafting_state *state, int64_t now_utc, bool held) {
    drafting_slot oldest = {0, false};
    for (size_t index = 0; index < DRAFTING_EVENTS_CAP; index++) {
        const drafting_event *event = &state->events[index];
        if (!drafting_event_has_ended(event, now_utc)) continue;
        if (oldest.found && !drafting_ended_before(event, &state->events[oldest.index])) continue;
        if (drafting_event_is_held(state, event->event_id) != held) continue;
        oldest = (drafting_slot){index, true};
    }
    return oldest;
}

drafting_slot drafting_find_oldest_ended(const drafting_state *state, int64_t now_utc) {
    drafting_slot slot = drafting_find_earliest_ended(state, now_utc, false);
    return slot.found ? slot : drafting_find_earliest_ended(state, now_utc, true);
}
