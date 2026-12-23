#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/posts_book/src/posts_book_internal.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

_Static_assert(sizeof(editorial_post_images_set) == offsetof(posting_pictures_change, images), "both lists have one head");

posting_pictures_list posts_pictures_of(const posts_state *state, const posts_entry *entry) {
    const posts_event_images *row;
    size_t slot;
    if (posting_approval_has_no_event(entry->event_id)) return posting_pictures_of(&state->pictures, entry->event_id);
    slot = posts_find_event_images(state, entry->event_id);
    if (slot >= POSTS_EVENTS_CAP) return (posting_pictures_list){.count = 0};
    row = &state->events[slot];
    return (posting_pictures_list){.images = row->images, .count = row->count <= POSTING_PICTURES_PER_EVENT ? row->count : 0u};
}

void posts_resolve_image_urls(const posts_state *state, const posts_entry *entry, core_str_t urls[EDITORIAL_IMAGES_MAX]) {
    posting_pictures_addresses(posts_pictures_of(state, entry), entry->images, entry->image_count, urls);
}

static bool posts_entry_is_closed(const posts_entry *entry) {
    return entry->is_live != 0 || entry->state == EDITORIAL_POST_WITHDRAWN_STATE || entry->state == EDITORIAL_POST_REJECTED_STATE;
}

static posting_pictures_held posts_held_pictures(const posts_state *state) {
    posting_pictures_held held = {{0}};
    for (size_t slot = 0; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &state->entries[slot];
        if (entry->state == 0 || !posting_approval_has_no_event(entry->event_id)) continue;
        posting_pictures_hold(&state->pictures, entry->event_id, posts_entry_is_closed(entry), &held);
    }
    return held;
}

posting_pictures_why posts_pictures_check(const posts_state *state, const editorial_post_images_set *event, ev_bytes tail) {
    posting_pictures_held held = posts_held_pictures(state);
    posting_pictures_change change = posting_pictures_change_of(event, tail.bytes, tail.len);
    return posting_pictures_would_set(&state->pictures, &change, &held);
}

bool posts_apply_post_images(posts_state *state, const editorial_post_images_set *event, ev_bytes tail) {
    posting_pictures_held held = posts_held_pictures(state);
    posting_pictures_change change = posting_pictures_change_of(event, tail.bytes, tail.len);
    if (posting_pictures_set(&state->pictures, &change, &held) != POSTING_PICTURES_OK) return false;
    posts_refresh_event_hashes(state, event->event_id);
    return true;
}
