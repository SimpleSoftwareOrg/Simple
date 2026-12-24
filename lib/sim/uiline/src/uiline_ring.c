#include <string.h>

#include "lib/sim/uiline/src/uiline_internal.h"

static uint32_t until_edge(uint32_t place, uint32_t len) {
    uint32_t edge = UILINE_RING_BYTES - place;
    return len < edge ? len : edge;
}

void uiline_ring_put(uiline_ring *ring, const void *bytes, uint32_t len) {
    const unsigned char *from = bytes;
    uint32_t place = (ring->start + ring->len) % UILINE_RING_BYTES;
    uint32_t first = until_edge(place, len);
    memcpy(ring->bytes + place, from, first);
    memcpy(ring->bytes, from + first, len - first);
    ring->len += len;
}

void uiline_ring_skip(uiline_ring *ring, uint32_t len) {
    ring->start = (ring->start + len) % UILINE_RING_BYTES;
    ring->len -= len;
}

void uiline_ring_take(uiline_ring *ring, void *bytes, uint32_t len) {
    unsigned char *into = bytes;
    uint32_t first = until_edge(ring->start, len);
    memcpy(into, ring->bytes + ring->start, first);
    memcpy(into + first, ring->bytes, len - first);
    uiline_ring_skip(ring, len);
}

uint32_t uiline_ring_line(const uiline_ring *ring) {
    for (uint32_t index = 0; index < ring->len; index++) {
        if (ring->bytes[(ring->start + index) % UILINE_RING_BYTES] == '\n') return index;
    }
    return UINT32_MAX;
}
