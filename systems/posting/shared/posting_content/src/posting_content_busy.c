#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

static bool pc_has_begun(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = pc_find_post(state, post_id);
    uint32_t event;
    int64_t start;
    if (slot == PC_NO_SLOT) return true;
    event = posting_event_book_find(state->events, state->posts[slot].event_id);
    start = state->posts[slot].event_start_utc;
    if (event < POSTING_CONTENT_EVENTS_CAP && state->events[event].has_core != 0) start = state->events[event].start_utc;
    return start > 0 && start <= posting_event_times_now(&state->times);
}

static void pc_note_busy(posting_content_busy *busy, const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t *count) {
    if (busy->scheduled + busy->under_way + busy->live + busy->leaving == 0) memcpy(busy->first_post, post_id, EDITORIAL_ID_BYTES);
    *count += 1u;
}

static bool pc_is_under_way(const posting_content_pub *pub) {
    if (pub->state == EDITORIAL_PUB_DUE_STATE || pub->state == EDITORIAL_PUB_IN_FLIGHT_STATE) return true;
    return pub->state == EDITORIAL_PUB_UNKNOWN_STATE || posting_book_is_unclear(pub, true);
}

static void pc_note_online(posting_content_busy *busy, const posting_content_state *state, const posting_content_pub *pub) {
    uint32_t slot = pc_find_post(state, pub->post_id);
    if (posting_book_online(state->pubs, pub->post_id) != pub) return;
    if (slot != PC_NO_SLOT && state->posts[slot].state == EDITORIAL_POST_WITHDRAWN_STATE) pc_note_busy(busy, pub->post_id, &busy->leaving);
    else if (!pc_has_begun(state, pub->post_id)) pc_note_busy(busy, pub->post_id, &busy->live);
}

static bool pc_waits_for_its_time(const posting_content_state *state, const posting_content_post *post) {
    if (post->used == 0 || post->state != EDITORIAL_POST_SCHEDULED_STATE || pc_has_begun(state, post->post_id)) return false;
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
        if (pc_is_under_way(pub)) pc_note_busy(&busy, pub->post_id, &busy.under_way);
        else pc_note_online(&busy, state, pub);
    }
    for (uint32_t slot = 0; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        const posting_content_post *post = &state->posts[slot];
        if (post->channel == channel && pc_waits_for_its_time(state, post)) pc_note_busy(&busy, post->post_id, &busy.scheduled);
    }
    return busy;
}
