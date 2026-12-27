#include <string.h>

#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_content/src/posting_content_glue.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

enum { PICTURES_MICROS_PER_S = 1000000 };

_Static_assert(sizeof(calendar_image_row) == sizeof(posting_pictures_image), "the calendar's rows are pictures");
_Static_assert(sizeof(calendar_event_images_set) == offsetof(posting_pictures_change, images), "both lists have one head");
_Static_assert(sizeof(editorial_post_images_set) == sizeof(calendar_event_images_set), "both lists have one head");

core_str_t posting_content_image_base(const posting_content_state *state) {
    if (state->has_image_base == 0 || state->image_base_bytes > POSTING_CONTENT_IMAGE_BASE_MAX) return (core_str_t){NULL, 0};
    return (core_str_t){.ptr = state->image_base, .len = state->image_base_bytes};
}

posting_pictures_list posting_content_pictures_of(const posting_content_state *state, const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    const posting_send_facts facts = pc_facts_of(state, 0);
    return posting_send_pictures_of(&facts, event_id);
}

bool posting_content_picture_out(const posting_content_state *state, const posting_content_picture *picture,
                                 posting_route_address *dest) {
    const posting_send_facts facts = pc_facts_of(state, picture->channel);
    return posting_send_picture_out(&facts, picture, dest);
}

bool posting_content_picture_count(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                   posting_content_pictures *dest) {
    uint32_t slot = pc_find_post(state, post_id);
    if (slot == PC_NO_SLOT) return false;
    const posting_send_facts facts = pc_facts_of(state, state->posts[slot].channel);
    posting_send_count_pictures(&facts, &state->posts[slot], dest);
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

int64_t pc_seconds_of(int64_t time_us) {
    return posting_zone_floor_div(time_us, PICTURES_MICROS_PER_S);
}

bool pc_same_pictures(posting_pictures_list held, const posting_pictures_change *change) {
    if (held.count != change->count) return false;
    return change->count == 0 || memcmp(held.images, change->images, change->bytes) == 0;
}

void posting_content_book_on_pics(void *raw, const ev_head *head, const editorial_post_images_set *event, ev_bytes tail) {
    posting_content_state *state = raw;
    posting_pictures_held held = pc_held_pictures(state);
    posting_pictures_change change = posting_pictures_change_of(event, tail.bytes, tail.len);
    bool is_same = pc_same_pictures(posting_pictures_of(&state->pictures, change.event_id), &change);
    uint32_t slot;
    if (posting_pictures_set(&state->pictures, &change, &held) != POSTING_PICTURES_OK) pc_bump_unapplied(state);
    else if (!is_same) {
        slot = posting_pictures_find(&state->pictures, change.event_id);
        if (slot < POSTING_PICTURES_ROWS) state->composed_listed_utc[slot] = pc_seconds_of(head->time_us);
    }
    pc_keep_hashes_without_event(state);
}

static int64_t pc_listed_utc(const posting_content_state *state, const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot;
    if (posting_approval_has_no_event(event_id)) {
        slot = posting_pictures_find(&state->pictures, event_id);
        return slot < POSTING_PICTURES_ROWS ? state->composed_listed_utc[slot] : 0;
    }
    slot = pc_find_event(state, event_id);
    return slot < POSTING_CONTENT_EVENTS_CAP ? state->event_listed_utc[slot] : 0;
}

int64_t posting_content_since(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = pc_find_post(state, post_id);
    int64_t written;
    int64_t listed;
    if (slot == PC_NO_SLOT) return 0;
    written = state->posts[slot].revision_utc;
    if (written <= 0) return 0;
    listed = pc_listed_utc(state, state->posts[slot].event_id);
    return (listed > written ? listed : written) - 1;
}

posting_pictures_why posting_content_pictures_check(const posting_content_state *state, const editorial_post_images_set *event,
                                                    ev_bytes tail) {
    posting_pictures_held held = pc_held_pictures(state);
    posting_pictures_change change = posting_pictures_change_of(event, tail.bytes, tail.len);
    posting_pictures_why why = posting_pictures_would_set(&state->pictures, &change, &held);
    if (why != POSTING_PICTURES_OK && why != POSTING_PICTURES_FULL) return why;
    return posting_pictures_change_under_base(&change, posting_content_image_base(state)) ? why : POSTING_PICTURES_OUTSIDE_BASE;
}

void pc_fill_images(const posting_content_state *state, const posting_content_post *post, posting_content_view *dest) {
    uint8_t count = post->image_count <= POSTING_CONTENT_IMAGES_MAX ? post->image_count : 0;
    core_str_t urls[EDITORIAL_IMAGES_MAX];
    posting_content_picture picture = {.event_id = post->event_id, .channel = dest->channel};
    posting_route_address address;
    dest->image_count = count;
    posting_pictures_addresses(posting_content_pictures_of(state, post->event_id), post->images, count, urls);
    for (uint8_t idx = 0; idx < count; idx++) {
        const char *slot = post->images + (size_t)idx * EDITORIAL_IMAGE_NAME_BYTES;
        size_t name_bytes = posting_pictures_name_bytes(slot);
        posting_content_image *img = &dest->images[idx];
        memcpy(&img->variant_len, &name_bytes, 1);
        memcpy(img->variant, slot, name_bytes);
        picture.stored = urls[idx];
        if (!posting_content_picture_out(state, &picture, &address)) continue;
        img->has_url = 1;
        img->url_len = address.len;
        memcpy(img->url, address.text, sizeof img->url);
    }
}
