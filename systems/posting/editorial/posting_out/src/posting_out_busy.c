#include <string.h>

#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

static bool busy_has_begun(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = posting_book_find_post(state->posts, post_id);
    uint32_t event;
    int64_t start;
    if (slot >= POSTING_CONTENT_POSTS_CAP) return true;
    event = posting_event_book_find(state->events, state->posts[slot].event_id);
    start = state->posts[slot].event_start_utc;
    if (event < POSTING_CONTENT_EVENTS_CAP && state->events[event].has_core != 0) start = state->events[event].start_utc;
    start = posting_phase_start_of(state->posts[slot].event_id, start);
    return start > 0 && start <= posting_event_times_now(&state->times);
}

static void busy_note(posting_content_busy *busy, const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t *count) {
    if (busy->scheduled + busy->under_way + busy->live == 0) memcpy(busy->first_post, post_id, EDITORIAL_ID_BYTES);
    *count += 1u;
}

static bool busy_is_under_way(const posting_content_pub *pub) {
    if (pub->state == EDITORIAL_PUB_DUE_STATE || pub->state == EDITORIAL_PUB_IN_FLIGHT_STATE) return true;
    return pub->state == EDITORIAL_PUB_UNKNOWN_STATE || posting_book_is_unclear(pub, true);
}

static bool busy_is_live_ahead(const posting_content_state *state, const posting_content_pub *pub) {
    return posting_book_online(state->pubs, pub->post_id) == pub && !busy_has_begun(state, pub->post_id);
}

static bool busy_waits_for_its_time(const posting_content_state *state, const posting_content_post *post) {
    if (post->used == 0 || post->state != EDITORIAL_POST_SCHEDULED_STATE || busy_has_begun(state, post->post_id)) return false;
    for (uint32_t slot = 0; slot < POSTING_CONTENT_PUBS_CAP; slot++) {
        const posting_content_pub *pub = &state->pubs[slot];
        if (pub->used == 0 || pub->revision != post->revision) continue;
        if (memcmp(pub->post_id, post->post_id, EDITORIAL_ID_BYTES) == 0) return false;
    }
    return true;
}

posting_content_busy posting_content_busy_of(const posting_content_state *state, uint8_t channel) {
    posting_content_busy busy = {0};
    if (state == NULL) return busy;
    for (uint32_t slot = 0; slot < POSTING_CONTENT_PUBS_CAP; slot++) {
        const posting_content_pub *pub = &state->pubs[slot];
        if (pub->used == 0 || pub->channel != channel) continue;
        if (busy_is_under_way(pub)) busy_note(&busy, pub->post_id, &busy.under_way);
        else if (busy_is_live_ahead(state, pub)) busy_note(&busy, pub->post_id, &busy.live);
    }
    for (uint32_t slot = 0; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        const posting_content_post *post = &state->posts[slot];
        if (post->channel == channel && busy_waits_for_its_time(state, post)) busy_note(&busy, post->post_id, &busy.scheduled);
    }
    return busy;
}
