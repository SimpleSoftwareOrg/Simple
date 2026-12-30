#include <string.h>

#include "lib/fmt/sha256/sha256.h"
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

static uint64_t pc_mark_of(const posting_content_state *state, const posting_content_post *post) {
    core_str_t urls[POSTING_PICTURES_PER_POST];
    uint8_t parts[POSTING_PICTURES_PER_POST * SHA256_BYTES] = {0};
    uint8_t digest[SHA256_BYTES] = {0};
    uint64_t mark = 0;
    size_t index = 0;
    posting_pictures_addresses(posting_content_pictures_of(state, post->event_id), post->images, post->image_count, urls);
    while (index < POSTING_PICTURES_PER_POST &&
           sha256_of(urls[index].len > 0 ? urls[index].ptr : "", urls[index].len, parts + index * SHA256_BYTES)) index++;
    if (index == POSTING_PICTURES_PER_POST && sha256_of(parts, sizeof parts, digest)) memcpy(&mark, digest, sizeof mark);
    return mark;
}

void pc_note_set(const posting_content_state *state, posting_content_post *post, int64_t now_utc) {
    const uint64_t mark = pc_mark_of(state, post);
    for (size_t index = 0; index < POSTING_BOOK_PICTURE_SETS; index++) {
        posting_book_picture_set *set = &post->picture_sets[index];
        if (set->since_utc != 0 && set->mark != mark) continue;
        if (set->since_utc == 0) *set = (posting_book_picture_set){.mark = mark, .since_utc = now_utc};
        post->pictures_utc = set->since_utc;
        return;
    }
    post->pictures_utc = post->picture_sets[0].since_utc;
}

void pc_note_pictures(posting_content_state *state, const uint8_t event_id[EDITORIAL_ID_BYTES], int64_t time_us) {
    for (uint32_t slot = 0; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        posting_content_post *post = &state->posts[slot];
        if (post->used == 0 || post->pictures_utc <= 0 || memcmp(post->event_id, event_id, EDITORIAL_ID_BYTES) != 0) continue;
        pc_note_set(state, post, pc_seconds_of(time_us));
    }
}

void posting_content_book_on_pics(void *raw, const ev_head *head, const editorial_post_images_set *event, ev_bytes tail) {
    posting_content_state *state = raw;
    posting_pictures_held held = pc_held_pictures(state);
    posting_pictures_change change = posting_pictures_change_of(event, tail.bytes, tail.len);
    if (posting_pictures_set(&state->pictures, &change, &held) != POSTING_PICTURES_OK) pc_bump_unapplied(state);
    else pc_note_pictures(state, change.event_id, head->time_us);
    pc_keep_hashes_without_event(state);
}

int64_t posting_content_since(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = pc_find_post(state, post_id);
    if (slot == PC_NO_SLOT || state->posts[slot].picture_since_utc <= 0) return 0;
    return state->posts[slot].picture_since_utc - 1;
}

posting_pictures_why posting_content_pictures_check(const posting_content_state *state, const editorial_post_images_set *event,
                                                    ev_bytes tail) {
    posting_pictures_held held = pc_held_pictures(state);
    posting_pictures_change change = posting_pictures_change_of(event, tail.bytes, tail.len);
    posting_pictures_why why = posting_pictures_would_set(&state->pictures, &change, &held);
    if (why != POSTING_PICTURES_OK && why != POSTING_PICTURES_FULL) return why;
    return posting_pictures_change_under_base(&change, posting_content_image_base(state)) ? why : POSTING_PICTURES_OUTSIDE_BASE;
}

__attribute__((noinline)) static void fill_image_address(const posting_content_state *state,
                                                         const posting_content_picture *picture,
                                                         posting_content_image *img) {
    posting_route_address address;
    if (!posting_content_picture_out(state, picture, &address)) return;
    img->has_url = 1;
    img->url_len = address.len;
    memcpy(img->url, address.text, sizeof img->url);
}

void pc_fill_images(const posting_content_state *state, const posting_content_post *post, posting_content_view *dest) {
    uint8_t count = post->image_count <= POSTING_CONTENT_IMAGES_MAX ? post->image_count : 0;
    core_str_t urls[EDITORIAL_IMAGES_MAX];
    posting_content_picture picture = {.event_id = post->event_id, .channel = dest->channel};
    dest->image_count = count;
    posting_pictures_addresses(posting_content_pictures_of(state, post->event_id), post->images, count, urls);
    for (uint8_t idx = 0; idx < count; idx++) {
        const char *slot = post->images + (size_t)idx * EDITORIAL_IMAGE_NAME_BYTES;
        size_t name_bytes = posting_pictures_name_bytes(slot);
        posting_content_image *img = &dest->images[idx];
        memcpy(&img->variant_len, &name_bytes, 1);
        memcpy(img->variant, slot, name_bytes);
        picture.stored = urls[idx];
        fill_image_address(state, &picture, img);
    }
}
