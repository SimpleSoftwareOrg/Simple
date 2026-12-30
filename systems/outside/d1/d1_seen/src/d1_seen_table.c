#include <string.h>

#include "systems/outside/d1/d1_seen/src/d1_seen_glue.h"

const uint64_t d1_seen_start = 14695981039346656037u;
static const uint64_t digest_prime = 1099511628211u;

uint64_t d1_seen_mix(uint64_t digest, const void *bytes, size_t count) {
    const unsigned char *byte = bytes;
    for (size_t index = 0; index < count; index++) {
        digest ^= byte[index];
        digest *= digest_prime;
    }
    return digest;
}

uint8_t d1_seen_family_of(uint16_t operation) {
    if (operation == D1_OP_EVENTS) return D1_SEEN_EVENT;
    if (operation == D1_OP_SERIES) return D1_SEEN_SERIES;
    if (operation == D1_OP_RESV_ALL) return D1_SEEN_BOOKING;
    if (operation == D1_OP_EVENT_CONTENT) return D1_SEEN_CONTENT;
    return D1_SEEN_NONE;
}

static int order_of(uint8_t family, const uint8_t *ident, const d1_seen_row *row) {
    if (family != row->family) return family < row->family ? -1 : 1;
    return memcmp(ident, row->ident, D1_ID_BYTES);
}

static const uint32_t d1_seen_table_midpoint_divisor = 2u;

uint32_t d1_seen_above(const d1_seen_rows *seen, uint8_t family, const uint8_t *ident) {
    uint32_t low = 0;
    uint32_t high = seen->count < D1_SEEN_CAP ? seen->count : D1_SEEN_CAP;
    while (low < high) {
        uint32_t middle = low + (high - low) / d1_seen_table_midpoint_divisor;
        if (order_of(family, ident, &seen->rows[middle]) >= 0) low = middle + 1u;
        else high = middle;
    }
    return low;
}

uint32_t d1_seen_first_of(const d1_seen_rows *seen, uint8_t family) {
    uint32_t place = 0;
    uint32_t count = seen->count < D1_SEEN_CAP ? seen->count : D1_SEEN_CAP;
    while (place < count && seen->rows[place].family < family) place++;
    return place;
}

const d1_seen_row *d1_seen_find(const d1_seen_rows *seen, uint8_t family, const uint8_t ident[D1_ID_BYTES]) {
    uint32_t place;
    if (seen == NULL) return NULL;
    place = d1_seen_above(seen, family, ident);
    if (place == 0 || order_of(family, ident, &seen->rows[place - 1u]) != 0) return NULL;
    return &seen->rows[place - 1u];
}

void d1_seen_bounds(const d1_seen_rows *seen, const d1_seen_span *span, uint32_t *from, uint32_t *upto) {
    *from = span->after != NULL ? d1_seen_above(seen, span->family, span->after) : d1_seen_first_of(seen, span->family);
    *upto = span->before != NULL ? d1_seen_above(seen, span->family, span->before) : d1_seen_first_of(seen, span->family + 1u);
    if (span->before != NULL && d1_seen_find(seen, span->family, span->before) != NULL) *upto -= 1u;
    if (*upto < *from) *upto = *from;
}

uint32_t d1_seen_inside(const d1_seen_rows *seen, const d1_seen_span *span) {
    uint32_t from;
    uint32_t upto;
    if (seen == NULL) return 0;
    d1_seen_bounds(seen, span, &from, &upto);
    return upto - from;
}
