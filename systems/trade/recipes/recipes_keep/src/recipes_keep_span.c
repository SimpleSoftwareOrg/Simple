#include <string.h>

#include "systems/trade/recipes/recipes_keep/src/recipes_keep_part.h"

static const uint32_t HALF_DIVISOR = 2u;

uint32_t recipes_keep_bounded(uint32_t count, uint32_t cap) {
    return count < cap ? count : cap;
}

static uint32_t key_at(const void *base, uint32_t stride, uint32_t place) {
    uint32_t key;
    memcpy(&key, (const unsigned char *)base + (size_t)place * stride, sizeof key);
    return key;
}

uint32_t recipes_keep_lower(const void *base, uint32_t count, uint32_t stride, uint32_t key) {
    uint32_t low = 0;
    uint32_t high = count;
    while (low < high) {
        uint32_t middle = low + (high - low) / HALF_DIVISOR;
        if (key_at(base, stride, middle) < key) {
            low = middle + 1u;
        } else {
            high = middle;
        }
    }
    return low;
}

uint32_t recipes_keep_find(const void *base, uint32_t count, uint32_t stride, uint32_t key) {
    uint32_t place = recipes_keep_lower(base, count, stride, key);
    if (place < count && key_at(base, stride, place) == key) return place;
    return RECIPES_KEEP_NONE;
}

uint32_t recipes_keep_open(const recipes_keep_span *span, uint32_t key) {
    unsigned char *base = span->base;
    uint32_t count = recipes_keep_bounded(*span->count, span->cap);
    uint32_t place = recipes_keep_lower(base, count, span->stride, key);
    if (place < count && key_at(base, span->stride, place) == key) return place;
    if (count >= span->cap) return RECIPES_KEEP_NONE;
    memmove(base + (size_t)(place + 1u) * span->stride, base + (size_t)place * span->stride, (size_t)(count - place) * span->stride);
    memset(base + (size_t)place * span->stride, 0, span->stride);
    memcpy(base + (size_t)place * span->stride, &key, sizeof key);
    *span->count = count + 1u;
    return place;
}

void recipes_keep_close(const recipes_keep_span *span, uint32_t key) {
    unsigned char *base = span->base;
    uint32_t count = recipes_keep_bounded(*span->count, span->cap);
    uint32_t place = recipes_keep_find(base, count, span->stride, key);
    if (place == RECIPES_KEEP_NONE) return;
    memmove(base + (size_t)place * span->stride, base + (size_t)(place + 1u) * span->stride,
            (size_t)(count - place - 1u) * span->stride);
    memset(base + (size_t)(count - 1u) * span->stride, 0, span->stride);
    *span->count = count - 1u;
}
