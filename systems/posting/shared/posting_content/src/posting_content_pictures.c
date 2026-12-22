#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_glue.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

_Static_assert(sizeof(calendar_image_row) == sizeof(posting_pictures_image), "the calendar's rows are pictures");
_Static_assert(sizeof(calendar_event_images_set) == offsetof(posting_pictures_change, images), "both lists have one head");
_Static_assert(sizeof(editorial_post_images_set) == sizeof(calendar_event_images_set), "both lists have one head");

core_str_t posting_content_image_base(const posting_content_state *state) {
    if (state->has_image_base == 0 || state->image_base_bytes > POSTING_CONTENT_IMAGE_BASE_MAX) return (core_str_t){NULL, 0};
    return (core_str_t){.ptr = state->image_base, .len = state->image_base_bytes};
}

posting_pictures_list posting_content_pictures_of(const posting_content_state *state, const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    const posting_content_event *event;
    uint32_t slot;
    if (posting_approval_has_no_event(event_id)) return posting_pictures_of(&state->pictures, event_id);
    slot = pc_find_event(state, event_id);
    if (slot == PC_NO_SLOT) return (posting_pictures_list){.count = 0};
    event = &state->events[slot];
    if (event->has_images == 0 || event->images_count > CALENDAR_IMAGES_MAX) return (posting_pictures_list){.count = 0};
    return (posting_pictures_list){.images = event->images, .count = event->images_count};
}

bool posting_content_picture_count(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                   posting_content_pictures *dest) {
    uint32_t slot = pc_find_post(state, post_id);
    const posting_content_post *post;
    if (slot == PC_NO_SLOT) return false;
    post = &state->posts[slot];
    dest->named = post->image_count;
    dest->ready = posting_pictures_ready(posting_content_pictures_of(state, post->event_id), post->images, post->image_count,
                                         posting_content_image_base(state));
    return true;
}

static bool pc_post_is_closed(const posting_content_post *post) {
    return post->is_live != 0 || post->state == EDITORIAL_POST_WITHDRAWN_STATE || post->state == EDITORIAL_POST_REJECTED_STATE;
}

static posting_pictures_held pc_held_pictures(const posting_content_state *state) {
    posting_pictures_held held = {{0}};
    for (uint32_t slot = 0; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        const posting_content_post *post = &state->posts[slot];
        if (post->used != 0) posting_pictures_hold(&state->pictures, post->event_id, pc_post_is_closed(post), &held);
    }
    return held;
}

void posting_content_book_on_pics(void *raw, const ev_head *head, const editorial_post_images_set *event, ev_bytes tail) {
    posting_content_state *state = raw;
    posting_pictures_held held = pc_held_pictures(state);
    posting_pictures_change change = posting_pictures_change_of(event, tail.bytes, tail.len);
    (void)head;
    if (posting_pictures_set(&state->pictures, &change, &held) != POSTING_PICTURES_OK) pc_bump_unapplied(state);
}

posting_pictures_why posting_content_pictures_check(const posting_content_state *state, const editorial_post_images_set *event,
                                                    ev_bytes tail) {
    posting_pictures_held held = pc_held_pictures(state);
    posting_pictures_change change = posting_pictures_change_of(event, tail.bytes, tail.len);
    posting_pictures_why why = posting_pictures_would_set(&state->pictures, &change, &held);
    if (why != POSTING_PICTURES_OK && why != POSTING_PICTURES_FULL) return why;
    return posting_pictures_change_under_base(&change, posting_content_image_base(state)) ? why : POSTING_PICTURES_OUTSIDE_BASE;
}
