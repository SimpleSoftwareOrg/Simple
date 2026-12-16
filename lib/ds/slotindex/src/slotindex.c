#include "lib/ds/slotindex/slotindex.h"

enum { BUCKET_SHIFT = 16 };

static const uint32_t golden_ratio = 2654435761u;
static const uint32_t fnv_start = 2166136261u;
static const uint32_t fnv_prime = 16777619u;

static uint32_t slot_of(uint32_t link) {
    return link == 0 || link > SLOTINDEX_SLOTS ? SLOTINDEX_NONE : link - 1u;
}

uint32_t slotindex_of_number(uint32_t number) {
    return (number * golden_ratio) >> BUCKET_SHIFT;
}

uint32_t slotindex_of_bytes(const unsigned char *bytes, uint32_t count) {
    uint32_t hash = fnv_start;
    for (uint32_t index = 0; index < count; index++) hash = (hash ^ bytes[index]) * fnv_prime;
    return slotindex_of_number(hash);
}

uint32_t slotindex_first(const slotindex *index, uint32_t bucket) {
    return slot_of(index->first[bucket % SLOTINDEX_SLOTS]);
}

uint32_t slotindex_next(const slotindex *index, uint32_t slot) {
    return slot < SLOTINDEX_SLOTS ? slot_of(index->after[slot]) : SLOTINDEX_NONE;
}

void slotindex_add(slotindex *index, uint32_t bucket, uint32_t slot) {
    uint32_t *first = &index->first[bucket % SLOTINDEX_SLOTS];
    if (slot >= SLOTINDEX_SLOTS) return;
    index->after[slot] = *first;
    *first = slot + 1u;
}

void slotindex_drop(slotindex *index, uint32_t bucket, uint32_t slot) {
    uint32_t *link = &index->first[bucket % SLOTINDEX_SLOTS];
    if (slot >= SLOTINDEX_SLOTS) return;
    for (uint32_t steps = 0; steps < SLOTINDEX_SLOTS && slot_of(*link) != SLOTINDEX_NONE; steps++) {
        if (*link == slot + 1u) {
            *link = index->after[slot];
            index->after[slot] = 0;
            return;
        }
        link = &index->after[slot_of(*link)];
    }
}
