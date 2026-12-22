#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/posts/src/posts_internal.h"

static bool posts_image_variant_ok(const char *variant, uint8_t var_len) {
    if (var_len == 0 || var_len > CALENDAR_IMAGE_VARIANT_MAX) return false;
    for (uint8_t idx = 0; idx < var_len; idx++) {
        if (!posts_valid_image_char((unsigned char)variant[idx])) return false;
    }
    return true;
}

static bool posts_image_url_ok(const char *url, uint16_t url_len) {
    static const char prefix[] = "https://";
    unsigned char first;
    if (url_len < 9u || url_len > CALENDAR_IMAGE_URL_MAX || memcmp(url, prefix, 8u) != 0) return false;
    first = (unsigned char)url[8];
    if (first == '/' || first == '?' || first == '#') return false;
    for (uint16_t idx = 0; idx < url_len; idx++) {
        unsigned char byte = (unsigned char)url[idx];
        if (byte < 0x21u || byte > 0x7Eu) return false;
    }
    return true;
}

static bool posts_image_row_ok(const calendar_image_row *row) {
    if (row->reserved != 0 || !posts_is_zero(row->pad, sizeof row->pad)) return false;
    if (!posts_image_variant_ok(row->variant, row->var_len)) return false;
    return posts_image_url_ok(row->url, row->url_len);
}

static bool posts_images_tail_ok(const calendar_event_images_set *event, ev_bytes tail) {
    uint32_t need = (uint32_t)event->count * CALENDAR_IMAGE_ROW_BYTES;
    calendar_image_row row;
    if (posts_is_zero(event->event_id, CALENDAR_ID_BYTES) || event->count > CALENDAR_IMAGES_MAX) return false;
    if (event->cut > 1u || need != tail.len || !posts_is_zero(event->reserved, sizeof event->reserved)) return false;
    if (need > 0 && tail.bytes == NULL) return false;
    for (uint8_t idx = 0; idx < event->count; idx++) {
        memcpy(&row, tail.bytes + (size_t)idx * CALENDAR_IMAGE_ROW_BYTES, sizeof row);
        if (!posts_image_row_ok(&row)) return false;
    }
    return true;
}

static size_t posts_find_event_images(const posts_state *state, const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    for (size_t idx = 0; idx < POSTS_EVENTS_CAP; idx++) {
        if (state->events[idx].used != 0 &&
            memcmp(state->events[idx].event_id, event_id, EDITORIAL_ID_BYTES) == 0) {
            return idx;
        }
    }
    return POSTS_EVENTS_CAP;
}

static size_t posts_alloc_event_images(const posts_state *state, const uint8_t event_id[EDITORIAL_ID_BYTES],
                                       int64_t now_utc) {
    size_t existing = posts_find_event_images(state, event_id);
    if (existing < POSTS_EVENTS_CAP) return existing;
    for (size_t idx = 0; idx < POSTS_EVENTS_CAP; idx++) {
        if (state->events[idx].used == 0) return idx;
    }
    return posts_find_evictable_row(state, now_utc);
}

static void posts_refresh_event_hashes(posts_state *state, const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    for (size_t idx = 0; idx < POSTS_CAP; idx++) {
        if (state->entries[idx].state == 0) continue;
        if (memcmp(state->entries[idx].event_id, event_id, EDITORIAL_ID_BYTES) != 0) continue;
        (void)posts_entry_hash(state, idx, state->entries[idx].content_hash);
    }
}

static posts_event_images *posts_claim_row(posts_state *state, size_t slot, const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    posts_event_images *row = &state->events[slot];
    uint8_t evicted[EDITORIAL_ID_BYTES];
    bool replaces = row->used != 0 && memcmp(row->event_id, event_id, EDITORIAL_ID_BYTES) != 0;
    memcpy(evicted, row->event_id, EDITORIAL_ID_BYTES);
    memset(row, 0, sizeof *row);
    if (replaces) posts_refresh_event_hashes(state, evicted);
    memcpy(row->event_id, event_id, EDITORIAL_ID_BYTES);
    row->used = 1u;
    return row;
}

static bool posts_apply_event_images(posts_state *state, const ev_head *head, const calendar_event_images_set *event,
                                     ev_bytes tail) {
    size_t slot;
    uint32_t need = (uint32_t)event->count * CALENDAR_IMAGE_ROW_BYTES;
    posts_event_images *dest;
    if (!posts_images_tail_ok(event, tail)) return false;
    slot = posts_alloc_event_images(state, event->event_id, posts_fold_time_utc(head));
    if (slot >= POSTS_EVENTS_CAP) return false;
    dest = posts_claim_row(state, slot, event->event_id);
    if (state->next_image_order < UINT64_MAX) state->next_image_order += 1u;
    dest->order = state->next_image_order;
    dest->count = event->count;
    if (need > 0) memcpy(dest->images, tail.bytes, need);
    posts_refresh_event_hashes(state, event->event_id);
    return true;
}

void posts_posts_on_event_images(posts_state *state, const ev_head *head,
                                 const calendar_event_images_set *event, ev_bytes tail) {
    if (state == NULL || head == NULL || event == NULL) return;
    if (!posts_apply_event_images(state, head, event, tail) && state->unapplied < UINT32_MAX) state->unapplied += 1u;
}

bool posts_fold_event_images(posts_state *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_images_set event;
    uint32_t fixed = sizeof event;
    ev_bytes tail;
    if (head->len < fixed) return false;
    memcpy(&event, payload, sizeof event);
    tail = (ev_bytes){.bytes = payload + fixed, .len = head->len - fixed};
    return posts_apply_event_images(state, head, &event, tail);
}

static size_t posts_slot_variant_len(const char slot[EDITORIAL_IMAGE_NAME_BYTES]) {
    size_t used = 0;
    while (used < EDITORIAL_IMAGE_NAME_BYTES && slot[used] != 0) used += 1u;
    return used;
}

static const calendar_image_row *posts_pick_event_image(const posts_event_images *bucket,
                                                        const char *variant, size_t var_len) {
    const calendar_image_row *best = NULL;
    uint8_t count = bucket->count <= CALENDAR_IMAGES_MAX ? bucket->count : 0u;
    for (uint8_t idx = 0; idx < count; idx++) {
        const calendar_image_row *row = &bucket->images[idx];
        if (row->var_len != var_len || memcmp(row->variant, variant, var_len) != 0) continue;
        if (best == NULL || row->order < best->order) best = row;
    }
    return best;
}

void posts_resolve_image_urls(const posts_state *state, const posts_entry *entry,
                              core_str_t urls[EDITORIAL_IMAGES_MAX]) {
    size_t slot = posts_find_event_images(state, entry->event_id);
    uint8_t count = entry->image_count <= EDITORIAL_IMAGES_MAX ? entry->image_count : 0u;
    for (uint8_t idx = 0; idx < EDITORIAL_IMAGES_MAX; idx++) urls[idx] = (core_str_t){NULL, 0};
    if (slot >= POSTS_EVENTS_CAP) return;
    for (uint8_t idx = 0; idx < count; idx++) {
        const char *name = entry->images + (size_t)idx * EDITORIAL_IMAGE_NAME_BYTES;
        size_t var_len = posts_slot_variant_len(name);
        const calendar_image_row *row = var_len > 0 ? posts_pick_event_image(&state->events[slot], name, var_len) : NULL;
        if (row != NULL && row->url_len <= CALENDAR_IMAGE_URL_MAX) {
            urls[idx] = (core_str_t){row->url, row->url_len};
        }
    }
}
