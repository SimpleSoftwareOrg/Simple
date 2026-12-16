#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/cases/cases_media/src/cases_media_glue.h"

static bool type_holds(uint8_t type) {
    return (type >= CASES_TYPE_JPEG && type <= CASES_TYPE_WEBM) || type == CASES_TYPE_QUICKTIME;
}

static bool codes_hold(const cases_media_set *event) {
    if (event->owner_kind < CASES_OWNER_CASE || event->owner_kind > CASES_OWNER_ARTICLE) return false;
    if (event->scope < CASES_SCOPE_STAFF || event->scope > CASES_SCOPE_CASE) return false;
    return type_holds(event->type);
}

static bool item_holds(const cases_media_set *event, ev_bytes tail) {
    if (event->media == 0u || event->owner == 0u || event->editor == 0u || !codes_hold(event)) return false;
    if (event->parts == 0u || event->parts > CASES_MEDIA_PARTS || tail.bytes == NULL) return false;
    return tail.len == (uint32_t)event->parts * CASES_HASH_BYTES;
}

static void link_part(cases_media_book *state, uint32_t part, uint32_t item) {
    uint32_t *head = &state->heads[cases_media_bucket(state->hashes[part].hash)];
    state->item_of[part] = item;
    state->next[part] = *head;
    *head = part + 1u;
}

static void keep_parts(cases_media_book *state, const unsigned char *bytes, uint32_t count) {
    uint32_t first = state->parts;
    memcpy(state->hashes[first].hash, bytes, (size_t)count * CASES_HASH_BYTES);
    for (uint32_t part = first; part < first + count; part++) link_part(state, part, state->count);
    state->parts = first + count;
}

void cases_media_book_on_media_set(cases_media_book *state, const ev_head *head, const cases_media_set *event, ev_bytes tail) {
    if (!item_holds(event, tail) || !cases_media_room(state, 1, event->parts) || cases_media_find(state, event->media) != NULL) {
        if (state->dropped < UINT32_MAX) state->dropped++;
        return;
    }
    state->items[state->count] = (cases_media_item){.stored_us = head->time_us, .bytes = event->bytes, .media = event->media,
                                                    .owner = event->owner, .editor = event->editor, .first = state->parts,
                                                    .owner_kind = event->owner_kind, .scope = event->scope,
                                                    .type = event->type, .parts = event->parts};
    keep_parts(state, tail.bytes, event->parts);
    state->count++;
}

void cases_media_book_on_erased(cases_media_book *state, const ev_head *head, const cases_erased *event, ev_bytes tail) {
    uint32_t count = cases_media_bounded(state->count, CASES_MEDIA_ITEMS);
    (void)head;
    (void)tail;
    if (event->target_kind != CASES_TARGET_CASE || event->target == 0u) return;
    for (uint32_t index = 0; index < count; index++) {
        cases_media_item *item = &state->items[index];
        if (item->owner_kind == CASES_OWNER_CASE && item->owner == event->target) item->erased = 1;
    }
}

void cases_media_book_on_media_removed(cases_media_book *state, const ev_head *head, const cases_media_removed *event) {
    uint32_t count = cases_media_bounded(state->count, CASES_MEDIA_ITEMS);
    (void)head;
    for (uint32_t index = 0; index < count; index++) {
        cases_media_item *item = &state->items[index];
        if (item->media == event->media && cases_media_of_article(item, event->article)) item->erased = 1;
    }
}
