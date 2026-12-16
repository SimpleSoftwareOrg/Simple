#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/cases/cases_keep/cases_keep.h"
#include "systems/house/cases/cases_media/src/cases_media_glue.h"

enum { NUMBER_SHIFT = 32 };

uint32_t cases_media_bounded(uint32_t count, uint32_t most) {
    return count < most ? count : most;
}

uint32_t cases_media_bucket(const uint8_t hash[CASES_HASH_BYTES]) {
    return (hash[0] | (uint32_t)hash[1] << 8) % CASES_MEDIA_BUCKETS;
}

const cases_media_item *cases_media_find(const cases_media_book *book, uint32_t media) {
    uint32_t count = cases_media_bounded(book->count, CASES_MEDIA_ITEMS);
    if (media == 0u) return NULL;
    for (uint32_t index = 0; index < count; index++) {
        if (book->items[index].media == media) return &book->items[index];
    }
    return NULL;
}

const cases_media_part *cases_media_parts(const cases_media_book *book, const cases_media_item *item) {
    uint32_t used = cases_media_bounded(book->parts, CASES_MEDIA_POOL_PARTS);
    if (item->parts == 0u || item->parts > CASES_MEDIA_PARTS) return NULL;
    if (item->first > used || item->parts > used - item->first) return NULL;
    return &book->hashes[item->first];
}

const cases_media_part *cases_media_whole(const cases_media_book *book, const cases_media_item *item) {
    uint32_t count = cases_media_bounded(book->count, CASES_MEDIA_ITEMS);
    for (uint32_t index = 0; index < count; index++) {
        if (&book->items[index] == item) return &book->whole[index];
    }
    return NULL;
}

bool cases_media_room(const cases_media_book *book, uint32_t items, uint32_t parts) {
    if (book->count > CASES_MEDIA_ITEMS || book->parts > CASES_MEDIA_POOL_PARTS) return false;
    return items <= CASES_MEDIA_ITEMS - book->count && parts <= CASES_MEDIA_POOL_PARTS - book->parts;
}

static bool part_living(const cases_media_book *book, uint32_t part) {
    uint32_t item = book->item_of[part];
    return item < cases_media_bounded(book->count, CASES_MEDIA_ITEMS) && book->items[item].erased == 0u;
}

uint32_t cases_media_fate(const cases_media_book *book, const uint8_t hash[CASES_HASH_BYTES]) {
    uint32_t used = cases_media_bounded(book->parts, CASES_MEDIA_POOL_PARTS);
    uint32_t link = book->heads[cases_media_bucket(hash)];
    uint32_t fate = CASES_MEDIA_UNKNOWN;
    for (uint32_t step = 0; step < used && link != 0u && link <= used; step++) {
        uint32_t part = link - 1u;
        link = book->next[part];
        if (memcmp(book->hashes[part].hash, hash, CASES_HASH_BYTES) != 0) continue;
        if (part_living(book, part)) return CASES_MEDIA_USED;
        fate = CASES_MEDIA_ERASED;
    }
    return fate;
}

uint32_t cases_media_new_number(const cases_media_book *book, const cases_media_desk *desk, uint64_t seed) {
    uint64_t value = seed;
    for (uint32_t tries = 0; tries < CASES_MEDIA_ID_TRIES; tries++) {
        uint32_t candidate = 0;
        value = cases_keep_mix(value);
        candidate = (value >> NUMBER_SHIFT) & UINT32_MAX;
        if (candidate == 0u || cases_media_find(book, candidate) != NULL) continue;
        if (cases_media_upload_of(desk, candidate) == NULL) return candidate;
    }
    return 0;
}
