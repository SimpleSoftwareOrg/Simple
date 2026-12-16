#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/ds/slotindex/slotindex.h"

enum { SLOTS = 64, BUCKETS = 8, FREE = BUCKETS, LAST = SLOTINDEX_SLOTS - SLOTS };

static slotindex g_index;
static uint32_t g_bucket_of[SLOTS];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t held(uint32_t bucket) {
    uint32_t count = 0;
    for (uint32_t slot = 0; slot < SLOTS; slot++) count += g_bucket_of[slot] == bucket ? 1u : 0u;
    return count;
}

static void check(void) {
    for (uint32_t bucket = 0; bucket < BUCKETS; bucket++) {
        uint32_t seen = 0;
        uint32_t slot = slotindex_first(&g_index, bucket);
        for (; slot != SLOTINDEX_NONE && seen <= SLOTS; slot = slotindex_next(&g_index, slot)) {
            require(slot >= LAST && g_bucket_of[slot - LAST] == bucket);
            seen++;
        }
        require(seen == held(bucket));
    }
}

static void flip(uint32_t slot, uint32_t bucket) {
    if (g_bucket_of[slot] == FREE) {
        slotindex_add(&g_index, bucket, LAST + slot);
        g_bucket_of[slot] = bucket;
        return;
    }
    slotindex_drop(&g_index, bucket, LAST + slot);
    if (g_bucket_of[slot] == bucket) g_bucket_of[slot] = FREE;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    for (uint32_t slot = 0; slot < SLOTS; slot++) g_bucket_of[slot] = FREE;
    for (size_t index = 0; index + 1 < size; index += 2) {
        flip(data[index] % SLOTS, data[index + 1] % BUCKETS);
        check();
    }
    for (uint32_t slot = 0; slot < SLOTS; slot++) slotindex_drop(&g_index, g_bucket_of[slot], LAST + slot);
    return 0;
}
