#include <string.h>

#include "systems/posting/editorial/week_watch/src/week_watch_internal.h"

static uint32_t week_watch_post_slot(const week_watch_state *state, const uint8_t *post_id) {
    for (uint32_t index = 0; index < WEEK_WATCH_POSTS; index++) {
        if (state->posts[index].used != 0 && week_watch_same_id(state->posts[index].post_id, post_id)) return index;
    }
    return WEEK_WATCH_POSTS;
}

const week_watch_post *week_watch_find(const week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES]) {
    uint32_t slot = week_watch_post_slot(state, post_id);
    return slot < WEEK_WATCH_POSTS ? &state->posts[slot] : NULL;
}

/* A free place, else the place of the post whose week is the oldest. */
static week_watch_post *week_watch_post_seat(week_watch_state *state, const uint8_t *post_id) {
    uint32_t slot = week_watch_post_slot(state, post_id);
    uint32_t oldest = 0;
    if (slot < WEEK_WATCH_POSTS) return &state->posts[slot];
    for (slot = 0; slot < WEEK_WATCH_POSTS && state->posts[slot].used != 0; slot++) {
        if (state->posts[slot].start_utc < state->posts[oldest].start_utc) oldest = slot;
    }
    if (slot == WEEK_WATCH_POSTS) slot = oldest;
    memset(&state->posts[slot], 0, sizeof state->posts[slot]);
    memcpy(state->posts[slot].post_id, post_id, WEEK_WATCH_ID_BYTES);
    state->posts[slot].used = 1u;
    return &state->posts[slot];
}

static void week_watch_take_mark(const week_watch_state *state, int64_t week_start_utc, week_watch_mark *mark) {
    memset(mark, 0, sizeof *mark);
    mark->set = 1u;
    for (uint32_t index = 0; index < WEEK_WATCH_EVENTS; index++) {
        const week_watch_event *event = &state->events[index];
        if (event->has_core == 0 || !week_watch_public(event)) continue;
        if (!week_watch_in_week(state, week_start_utc, event->start_utc)) continue;
        if (mark->count < WEEK_WATCH_SEEN) mark->seen[mark->count++] = *event;
        else mark->cut = 1u;
    }
}

void week_watch_text(week_watch_state *state, const week_watch_written *written) {
    week_watch_post *post = week_watch_post_seat(state, written->post_id);
    post->revision = written->revision;
    post->brand = written->brand;
    post->channel = written->channel;
    post->start_utc = written->start_utc;
    if (post->written.set != 0 && memcmp(post->text_hash, written->text_hash, WEEK_WATCH_HASH_BYTES) == 0) return;
    memcpy(post->text_hash, written->text_hash, WEEK_WATCH_HASH_BYTES);
    week_watch_take_mark(state, post->start_utc, &post->written);
}

void week_watch_approved(week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES]) {
    uint32_t slot = week_watch_post_slot(state, post_id);
    if (slot < WEEK_WATCH_POSTS) state->posts[slot].sent = state->posts[slot].written;
}

void week_watch_online(week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES]) {
    uint32_t slot = week_watch_post_slot(state, post_id);
    if (slot < WEEK_WATCH_POSTS) state->posts[slot].online = state->posts[slot].sent;
}

void week_watch_editing(week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES],
                        const uint8_t pub_id[WEEK_WATCH_ID_BYTES]) {
    uint32_t slot = week_watch_post_slot(state, post_id);
    if (slot < WEEK_WATCH_POSTS) memcpy(state->posts[slot].edit_pub, pub_id, WEEK_WATCH_ID_BYTES);
}

const uint8_t *week_watch_edited(week_watch_state *state, const uint8_t pub_id[WEEK_WATCH_ID_BYTES]) {
    for (uint32_t index = 0; index < WEEK_WATCH_POSTS; index++) {
        week_watch_post *post = &state->posts[index];
        if (post->used == 0 || !week_watch_same_id(post->edit_pub, pub_id)) continue;
        post->online = post->sent;
        return post->post_id;
    }
    return NULL;
}

void week_watch_drop(week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES]) {
    uint32_t slot = week_watch_post_slot(state, post_id);
    if (slot < WEEK_WATCH_POSTS) memset(&state->posts[slot], 0, sizeof state->posts[slot]);
}

const week_watch_mark *week_watch_row_mark(const week_watch_post *post) {
    if (post->online.set != 0) return &post->online;
    return post->sent.set != 0 ? &post->written : NULL;
}
