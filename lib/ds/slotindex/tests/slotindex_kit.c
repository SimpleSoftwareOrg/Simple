#include "lib/ds/slotindex/tests/slotindex_kit.h"

#include <string.h>

void slotindex_kit_fill(slotindex *index, const void *rows, slotindex_kit_bucket bucket_of) {
    memset(index, 0, sizeof *index);
    for (uint32_t slot = 0; slot < SLOTINDEX_SLOTS; slot++) {
        uint32_t bucket = bucket_of(rows, slot);
        if (bucket != SLOTINDEX_NONE) slotindex_add(index, bucket, slot);
    }
}

static uint32_t rows_used(const void *rows, slotindex_kit_bucket bucket_of) {
    uint32_t used = 0;
    for (uint32_t slot = 0; slot < SLOTINDEX_SLOTS; slot++) used += bucket_of(rows, slot) != SLOTINDEX_NONE ? 1u : 0u;
    return used;
}

bool slotindex_kit_sound(const slotindex *index, const void *rows, slotindex_kit_bucket bucket_of) {
    uint32_t used = rows_used(rows, bucket_of);
    uint32_t listed = 0;
    for (uint32_t bucket = 0; bucket < SLOTINDEX_SLOTS; bucket++) {
        uint32_t slot = slotindex_first(index, bucket);
        for (; slot != SLOTINDEX_NONE; slot = slotindex_next(index, slot)) {
            if (listed >= used || bucket_of(rows, slot) != bucket) return false;
            listed++;
        }
    }
    return listed == used;
}
