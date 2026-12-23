#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/drafting_book/src/drafting_book_internal.h"

void drafting_init(drafting_state *state) {
    if (state == NULL) return;
    memset(state, 0, sizeof *state); state->window_days = DRAFTING_WINDOW_DEFAULT_DAYS;
}
uint16_t drafting_window_days(const drafting_state *state) {
    if (state == NULL) return DRAFTING_WINDOW_DEFAULT_DAYS;
    if (state->window_days < DRAFTING_WINDOW_MIN_DAYS || state->window_days > DRAFTING_WINDOW_MAX_DAYS)
        return DRAFTING_WINDOW_DEFAULT_DAYS;
    return state->window_days;
}
size_t drafting_routes(const drafting_state *state, drafting_route *out, size_t cap) {
    size_t count = 0; if (state == NULL) return 0;
    for (size_t index = 0; index < DRAFTING_ROUTES_CAP; index++) {
        if (state->routes[index].used == 0) continue;
        if (out != NULL && count < cap) out[count] = state->routes[index];
        count += 1u;
    }
    return count;
}
size_t drafting_channels(const drafting_state *state, drafting_channel *out, size_t cap) {
    size_t count = 0; if (state == NULL) return 0;
    for (size_t index = 0; index < DRAFTING_CHANNELS_CAP; index++) {
        if (state->channels[index].used == 0) continue;
        if (out != NULL && count < cap) out[count] = state->channels[index];
        count += 1u;
    }
    return count;
}
static void mark_event_channels(const drafting_state *state, const uint8_t event_id[CALENDAR_ID_BYTES],
                                uint8_t seen[DRAFTING_CHANNELS_CAP]) {
    for (size_t index = 0; index < DRAFTING_POSTS_CAP; index++) {
        const drafting_post *post = &state->posts[index];
        if (post->used == 0 || post->channel < 1u || post->channel > DRAFTING_CHANNELS_CAP) continue;
        if (memcmp(post->event_id, event_id, CALENDAR_ID_BYTES) == 0) seen[post->channel - 1u] = 1u;
    }
}
size_t drafting_event_channels(const drafting_state *state, const uint8_t event_id[CALENDAR_ID_BYTES],
                               uint8_t *out, size_t cap) {
    uint8_t seen[DRAFTING_CHANNELS_CAP]; size_t count = 0;
    if (state == NULL || event_id == NULL) return 0;
    memset(seen, 0, sizeof seen); mark_event_channels(state, event_id, seen);
    for (uint8_t channel = 1u; channel <= DRAFTING_CHANNELS_CAP; channel++) {
        if (seen[channel - 1u] == 0) continue;
        if (out != NULL && count < cap) out[count] = channel;
        count += 1u;
    }
    return count;
}

static bool event_waits_for_window(const drafting_state *state, const drafting_event *event,
                                   int64_t now_utc, uint16_t window_days) {
    if (event->used == 0 || event->has_core == 0 || event->core.status != DRAFTING_STATUS_PUBLISHED) return false;
    if (!drafting_waiting_window(now_utc, event->core.start_utc, window_days)) return false;
    return drafting_event_has_undrafted_route(state, event);
}

uint32_t drafting_waiting_count(const drafting_state *state) {
    uint32_t count = 0;
    uint16_t days = drafting_window_days(state);
    if (state == NULL || state->has_now == 0) return 0;
    for (size_t index = 0; index < DRAFTING_EVENTS_CAP; index++) {
        if (event_waits_for_window(state, &state->events[index], state->last_now_utc, days)) count += 1u;
    }
    return count;
}

static bool post_is_live_and_changed(const drafting_state *state, const posting_content_state *content, const drafting_post *post) {
    draft_form_aim aim = {.content = content, .channel = post->channel, .lang = {post->lang[0], post->lang[1]}};
    drafting_slot event_slot;
    uint8_t current_hash[EDITORIAL_HASH_BYTES];
    if (post->used == 0 || post->state == EDITORIAL_POST_WITHDRAWN_STATE) return false;
    if (!drafting_post_has_live(state, post->post_id, post->revision)) return false;
    if ((post->touched & DRAFTING_TOUCH_EDITED) != 0 && post->changed == 0) return false;
    event_slot = drafting_find_event_slot(state, post->event_id);
    if (!event_slot.found || state->events[event_slot.index].has_core == 0) return false;
    if (state->events[event_slot.index].core.status != DRAFTING_STATUS_PUBLISHED) return false;
    if (!drafting_source_hash(&state->events[event_slot.index], aim, current_hash)) return false;
    return memcmp(current_hash, post->source_hash, EDITORIAL_HASH_BYTES) != 0;
}

uint32_t drafting_live_changed_count(const drafting_state *state, const posting_content_state *content) {
    uint32_t count = 0;
    if (state == NULL) return 0;
    for (size_t index = 0; index < DRAFTING_POSTS_CAP; index++) {
        if (post_is_live_and_changed(state, content, &state->posts[index])) count += 1u;
    }
    return count;
}

uint32_t drafting_attention_count(const drafting_state *state) {
    uint32_t count = 0;
    if (state == NULL) return 0;
    for (size_t index = 0; index < DRAFTING_PUBS_CAP; index++) {
        if (state->pubs[index].used != 0 && (state->pubs[index].attention_mask & DRAFTING_PUB_TOLD) != 0) count += 1u;
    }
    return count;
}

uint32_t drafting_unapplied_count(const drafting_state *state) {
    return state == NULL ? 0 : state->unapplied;
}

const drafting_event *drafting_event_find(const drafting_state *state, const uint8_t event_id[CALENDAR_ID_BYTES]) {
    drafting_slot slot = drafting_find_event_slot(state, event_id);
    return slot.found ? &state->events[slot.index] : NULL;
}
const drafting_post *drafting_post_find(const drafting_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    drafting_slot slot = drafting_find_post_slot(state, post_id);
    return slot.found ? &state->posts[slot.index] : NULL;
}
const drafting_pub *drafting_pub_find(const drafting_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    drafting_slot slot = drafting_find_pub_slot(state, pub_id);
    return slot.found ? &state->pubs[slot.index] : NULL;
}
