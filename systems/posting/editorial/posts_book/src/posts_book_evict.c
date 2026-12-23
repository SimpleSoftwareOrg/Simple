#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/posts_book/src/posts_book_internal.h"

typedef enum posts_row_use {
    POSTS_ROW_WITHOUT_POSTS = 0,
    POSTS_ROW_FINISHED = 1,
    POSTS_ROW_HELD = 2
} posts_row_use;

static bool posts_entry_is_finished(const posts_entry *entry, int64_t now_utc) {
    if (entry->state == EDITORIAL_POST_WITHDRAWN_STATE || entry->state == EDITORIAL_POST_REJECTED_STATE) return true;
    return entry->event_start_utc < now_utc;
}

static posts_row_use posts_row_use_of(const posts_state *state, size_t row, int64_t now_utc) {
    posts_row_use use = POSTS_ROW_WITHOUT_POSTS;
    for (size_t idx = 0; idx < POSTS_CAP; idx++) {
        const posts_entry *entry = &state->entries[idx];
        if (entry->state == 0) continue;
        if (memcmp(entry->event_id, state->events[row].event_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (!posts_entry_is_finished(entry, now_utc)) return POSTS_ROW_HELD;
        use = POSTS_ROW_FINISHED;
    }
    return use;
}

static bool posts_row_is_older(const posts_state *state, size_t row, size_t best) {
    return best >= POSTS_EVENTS_CAP || state->events[row].order < state->events[best].order;
}

static size_t posts_find_row_of_unknown_end(const posts_state *state, int64_t now_utc) {
    size_t finished = POSTS_EVENTS_CAP;
    size_t without_posts = POSTS_EVENTS_CAP;
    for (size_t row = 0; row < POSTS_EVENTS_CAP; row++) {
        posts_row_use use;
        if (state->events[row].event_end_s != 0) continue;
        use = posts_row_use_of(state, row, now_utc);
        if (use == POSTS_ROW_FINISHED && posts_row_is_older(state, row, finished)) finished = row;
        if (use == POSTS_ROW_WITHOUT_POSTS && posts_row_is_older(state, row, without_posts)) without_posts = row;
    }
    return finished < POSTS_EVENTS_CAP ? finished : without_posts;
}

static bool posts_row_ended_before(const posts_event_images *left, const posts_event_images *right) {
    if (left->event_end_s != right->event_end_s) return left->event_end_s < right->event_end_s;
    return memcmp(left->event_id, right->event_id, EDITORIAL_ID_BYTES) < 0;
}

static size_t posts_find_ended_row(const posts_state *state, int64_t now_utc) {
    size_t best = POSTS_EVENTS_CAP;
    for (size_t idx = 0; idx < POSTS_EVENTS_CAP; idx++) {
        const posts_event_images *row = &state->events[idx];
        if (row->event_end_s == 0 || (int64_t)row->event_end_s >= now_utc) continue;
        if (best >= POSTS_EVENTS_CAP || posts_row_ended_before(row, &state->events[best])) best = idx;
    }
    return best;
}

static size_t posts_find_evictable_row(const posts_state *state, const posting_event_fact *fact, uint32_t end_s) {
    posting_event_phase phase = posting_event_times_phase(&state->times, fact->event_id);
    bool late = posting_event_times_is_late(&state->times, fact->time_us);
    int64_t now_utc = posting_event_times_now(&state->times);
    size_t slot = posts_find_ended_row(state, now_utc);
    if (phase == POSTING_EVENT_ENDED) {
        return slot < POSTS_EVENTS_CAP && state->events[slot].event_end_s <= end_s ? slot : POSTS_EVENTS_CAP;
    }
    if (slot < POSTS_EVENTS_CAP || (late && phase != POSTING_EVENT_UPCOMING)) return slot;
    return posts_find_row_of_unknown_end(state, now_utc);
}

static size_t posts_find_free_row(const posts_state *state) {
    for (size_t idx = 0; idx < POSTS_EVENTS_CAP; idx++) {
        if (state->events[idx].used == 0) return idx;
    }
    return POSTS_EVENTS_CAP;
}

void posts_clear_row(posts_state *state, posts_event_images *row) {
    uint8_t evicted[EDITORIAL_ID_BYTES];
    memcpy(evicted, row->event_id, EDITORIAL_ID_BYTES);
    memset(row, 0, sizeof *row);
    posts_refresh_event_hashes(state, evicted);
}

static uint32_t posts_end_from_times(const posts_state *state, const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    int64_t end_utc = 0;
    return posting_event_times_end(&state->times, event_id, &end_utc) ? posts_known_end(end_utc) : 0;
}

posts_event_images *posts_row_for_event(posts_state *state, const posting_event_fact *fact) {
    size_t slot = posts_find_event_images(state, fact->event_id);
    uint32_t end_s = posts_end_from_times(state, fact->event_id);
    if (slot < POSTS_EVENTS_CAP) return &state->events[slot];
    if (end_s == 0 && posting_event_times_phase(&state->times, fact->event_id) == POSTING_EVENT_ENDED) return NULL;
    slot = posts_find_free_row(state);
    if (slot >= POSTS_EVENTS_CAP) {
        slot = posts_find_evictable_row(state, fact, end_s);
        if (slot >= POSTS_EVENTS_CAP) return NULL;
        posts_clear_row(state, &state->events[slot]);
    }
    memcpy(state->events[slot].event_id, fact->event_id, EDITORIAL_ID_BYTES);
    state->events[slot].event_end_s = end_s;
    state->events[slot].used = 1u;
    return &state->events[slot];
}

bool posts_is_old_news(const posts_state *state, const posting_event_fact *fact) {
    if (!posting_event_times_is_late(&state->times, fact->time_us)) return false;
    return posting_event_times_phase(&state->times, fact->event_id) == POSTING_EVENT_ENDED;
}
