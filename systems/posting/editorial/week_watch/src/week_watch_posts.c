#include <string.h>

#include "systems/posting/editorial/week_watch/src/week_watch_internal.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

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

static uint32_t week_watch_left_out_slot(const week_watch_state *state, const uint8_t *post_id) {
    for (uint32_t index = 0; index < WEEK_WATCH_POSTS; index++) {
        if (state->left_out[index].used != 0 && week_watch_same_id(state->left_out[index].post_id, post_id)) return index;
    }
    return WEEK_WATCH_POSTS;
}

static void week_watch_leave_out(week_watch_state *state, const week_watch_written *written) {
    uint32_t slot = week_watch_left_out_slot(state, written->post_id);
    for (uint32_t index = 0; slot == WEEK_WATCH_POSTS && index < WEEK_WATCH_POSTS; index++) {
        if (state->left_out[index].used == 0) slot = index;
    }
    if (slot == WEEK_WATCH_POSTS) return;
    memcpy(state->left_out[slot].post_id, written->post_id, WEEK_WATCH_ID_BYTES);
    state->left_out[slot].start_utc = written->start_utc;
    state->left_out[slot].used = 1u;
}

static week_watch_post *week_watch_post_seat(week_watch_state *state, const uint8_t *post_id) {
    uint32_t slot = week_watch_post_slot(state, post_id);
    if (slot < WEEK_WATCH_POSTS) return &state->posts[slot];
    for (slot = 0; slot < WEEK_WATCH_POSTS && state->posts[slot].used != 0; slot++) {
    }
    if (slot == WEEK_WATCH_POSTS) return NULL;
    memset(&state->posts[slot], 0, sizeof state->posts[slot]);
    memcpy(state->posts[slot].post_id, post_id, WEEK_WATCH_ID_BYTES);
    state->posts[slot].used = 1u;
    return &state->posts[slot];
}

static void week_watch_forget_left_out(week_watch_state *state, const uint8_t *post_id) {
    uint32_t slot = week_watch_left_out_slot(state, post_id);
    if (slot < WEEK_WATCH_POSTS) memset(&state->left_out[slot], 0, sizeof state->left_out[slot]);
}

static bool week_watch_left_out_passed(const week_watch_state *state, uint32_t index, int64_t now_utc) {
    const week_watch_span span = {.post_id = state->left_out[index].post_id, .start_utc = state->left_out[index].start_utc};
    return week_watch_passed(state, &span, now_utc);
}

static bool week_watch_post_passed(const week_watch_state *state, uint32_t index, int64_t now_utc) {
    const week_watch_span span = {.post_id = state->posts[index].post_id, .start_utc = state->posts[index].start_utc};
    return week_watch_passed(state, &span, now_utc);
}

bool week_watch_expire(week_watch_state *state, int64_t now_utc, uint8_t post_id[WEEK_WATCH_ID_BYTES]) {
    for (uint32_t index = 0; index < WEEK_WATCH_POSTS; index++) {
        if (state->left_out[index].used != 0 && week_watch_left_out_passed(state, index, now_utc)) {
            memset(&state->left_out[index], 0, sizeof state->left_out[index]);
        }
    }
    for (uint32_t index = 0; index < WEEK_WATCH_POSTS; index++) {
        if (state->posts[index].used == 0 || !week_watch_post_passed(state, index, now_utc)) continue;
        memcpy(post_id, state->posts[index].post_id, WEEK_WATCH_ID_BYTES);
        post_nights_note_use(&state->names, post_id, POST_NIGHTS_ONLINE);
        memset(&state->posts[index], 0, sizeof state->posts[index]);
        return true;
    }
    return false;
}

bool week_watch_full(const week_watch_state *state, int64_t now_utc) {
    for (uint32_t index = 0; index < WEEK_WATCH_POSTS; index++) {
        if (state->posts[index].used == 0) return false;
        if (week_watch_post_passed(state, index, now_utc)) return false;
    }
    return true;
}

bool week_watch_is_left_out(const week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES]) {
    return week_watch_left_out_slot(state, post_id) < WEEK_WATCH_POSTS;
}

uint32_t week_watch_left_out_count(const week_watch_state *state, uint8_t first_post_id[WEEK_WATCH_ID_BYTES]) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < WEEK_WATCH_POSTS; index++) {
        if (state->left_out[index].used == 0) continue;
        if (count == 0) memcpy(first_post_id, state->left_out[index].post_id, WEEK_WATCH_ID_BYTES);
        count += 1u;
    }
    return count;
}

static void week_watch_mark_event(week_watch_mark *mark, const week_watch_event *event, uint32_t room) {
    if (mark->count >= room) {
        mark->cut = 1u;
        return;
    }
    mark->seen[mark->count] = *event;
    mark->count += 1u;
}

static void week_watch_take_mark(const week_watch_state *state, const week_watch_span *span, week_watch_mark *mark) {
    uint32_t named = 0;
    memset(mark, 0, sizeof *mark);
    mark->set = 1u;
    for (uint32_t index = 0; index < WEEK_WATCH_EVENTS; index++) {
        const week_watch_event *event = &state->events[index];
        if (event->has_core == 0 || !week_watch_public(event) || !week_watch_is_named(state, span->post_id, event->event_id)) continue;
        week_watch_mark_event(mark, event, WEEK_WATCH_MARKED);
        named += 1u;
    }
    for (uint32_t index = 0; index < WEEK_WATCH_EVENTS; index++) {
        const week_watch_event *event = &state->events[index];
        if (event->has_core == 0 || !week_watch_public(event) || week_watch_is_named(state, span->post_id, event->event_id)) continue;
        if (week_watch_in_week(state, span->start_utc, event->start_utc)) week_watch_mark_event(mark, event, named + WEEK_WATCH_SEEN);
    }
}

void week_watch_names(week_watch_state *state, const post_nights_fact *fact) {
    const uint32_t slot = week_watch_post_slot(state, fact->post_id);
    if (!post_nights_take(&state->names, &state->times, fact) || slot >= WEEK_WATCH_POSTS) return;
    memset(state->posts[slot].text_hash, 0, sizeof state->posts[slot].text_hash);
}

void week_watch_text(week_watch_state *state, const week_watch_written *written) {
    week_watch_post *post = week_watch_post_seat(state, written->post_id);
    post_nights_note_use(&state->names, written->post_id, POST_NIGHTS_DRAFT);
    if (post == NULL) {
        week_watch_leave_out(state, written);
        return;
    }
    week_watch_forget_left_out(state, written->post_id);
    post->revision = written->revision;
    post->newest = WEEK_WATCH_NEWEST_WAITS;
    post->brand = written->brand;
    post->channel = written->channel;
    post->start_utc = written->start_utc;
    if (post->written.set != 0 && memcmp(post->text_hash, written->text_hash, WEEK_WATCH_HASH_BYTES) == 0) return;
    memcpy(post->text_hash, written->text_hash, WEEK_WATCH_HASH_BYTES);
    week_watch_take_mark(state, &(week_watch_span){.post_id = post->post_id, .start_utc = post->start_utc}, &post->written);
}

void week_watch_approved(week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES]) {
    uint32_t slot = week_watch_post_slot(state, post_id);
    const bool is_online = slot < WEEK_WATCH_POSTS && state->posts[slot].newest == WEEK_WATCH_NEWEST_ONLINE;
    post_nights_note_use(&state->names, post_id, is_online ? POST_NIGHTS_ONLINE : POST_NIGHTS_WAITS);
    if (slot >= WEEK_WATCH_POSTS) return;
    week_watch_take_mark(state, &(week_watch_span){.post_id = post_id, .start_utc = state->posts[slot].start_utc}, &state->posts[slot].written);
    state->posts[slot].sent = state->posts[slot].written;
    if (state->posts[slot].newest == WEEK_WATCH_NEWEST_HELD) state->posts[slot].newest = WEEK_WATCH_NEWEST_WAITS;
}

bool week_watch_held(week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES]) {
    uint32_t slot = week_watch_post_slot(state, post_id);
    if (slot >= WEEK_WATCH_POSTS || state->posts[slot].online.set == 0) return false;
    if (state->posts[slot].newest == WEEK_WATCH_NEWEST_ONLINE) return false;
    state->posts[slot].newest = WEEK_WATCH_NEWEST_HELD;
    return true;
}

static void week_watch_came_online(week_watch_state *state, week_watch_post *post, const uint8_t *pub_id) {
    uint8_t newest_id[WEEK_WATCH_ID_BYTES];
    post->online = post->sent;
    if (!publications_key(post->post_id, post->revision, post->channel, newest_id)) return;
    if (!week_watch_same_id(newest_id, pub_id)) return;
    post->newest = WEEK_WATCH_NEWEST_ONLINE;
    post_nights_note_use(&state->names, post->post_id, POST_NIGHTS_ONLINE);
}

void week_watch_online(week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES],
                       const uint8_t pub_id[WEEK_WATCH_ID_BYTES]) {
    uint32_t slot = week_watch_post_slot(state, post_id);
    if (slot >= WEEK_WATCH_POSTS) post_nights_note_use(&state->names, post_id, POST_NIGHTS_ONLINE);
    else week_watch_came_online(state, &state->posts[slot], pub_id);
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
        week_watch_came_online(state, post, pub_id);
        return post->post_id;
    }
    return NULL;
}

void week_watch_withdrawn(week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES]) {
    week_watch_drop(state, post_id);
    post_nights_note_use(&state->names, post_id, POST_NIGHTS_STOPPED);
}

void week_watch_drop(week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES]) {
    uint32_t slot = week_watch_post_slot(state, post_id);
    week_watch_forget_left_out(state, post_id);
    if (slot < WEEK_WATCH_POSTS) memset(&state->posts[slot], 0, sizeof state->posts[slot]);
}

bool week_watch_rejected(week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES]) {
    uint32_t slot = week_watch_post_slot(state, post_id);
    const bool is_online = slot < WEEK_WATCH_POSTS && state->posts[slot].online.set != 0;
    post_nights_note_use(&state->names, post_id, is_online ? POST_NIGHTS_ONLINE : POST_NIGHTS_STOPPED);
    if (!is_online) {
        week_watch_drop(state, post_id);
        return false;
    }
    state->posts[slot].sent = state->posts[slot].online;
    state->posts[slot].newest = WEEK_WATCH_NEWEST_ONLINE;
    return true;
}

bool week_watch_changed_after_yes(const week_watch_state *state, const uint8_t post_id[WEEK_WATCH_ID_BYTES], int64_t now_utc) {
    const week_watch_post *post = week_watch_find(state, post_id);
    week_watch_change first;
    if (post == NULL) return false;
    return week_watch_changes(state, &(week_watch_since){.post = post, .mark = &post->sent, .now_utc = now_utc}, &first, 1u) > 0u;
}

const week_watch_mark *week_watch_row_mark(const week_watch_post *post) {
    if (post->online.set != 0) return &post->online;
    return post->sent.set != 0 ? &post->written : NULL;
}
