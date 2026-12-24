#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/sessioncast/sessioncast.h"
#include "lib/ds/sessioncast/src/sessioncast_internal.h"

enum { SIZE_EDGES = 3, HASH_SHIFT = 32 };

static const uint32_t size_edges[SIZE_EDGES] = {200, 600, 2000};
static const uint64_t golden_ratio = 0x9E3779B97F4A7C15u;

static uint32_t size_of(uint32_t lines) {
    uint32_t size = 0;
    while (size < SIZE_EDGES && lines > size_edges[size]) size++;
    return size;
}

uint32_t sessioncast_narrowest(const sessioncast_who *who) {
    return who->lines == DEMAND_UNKNOWN ? SESSIONCAST_FROM_MODEL : SESSIONCAST_FROM_SIZE;
}

sessioncast_key sessioncast_key_of(const sessioncast_who *who, uint32_t width) {
    sessioncast_key key = {.width = width, .role = who->role};
    if (width != SESSIONCAST_FROM_ROLE) key.model = who->model;
    if (width == SESSIONCAST_FROM_SIZE) key.size = size_of(who->lines);
    return key;
}

bool sessioncast_holds(const sessioncast_row *row, const sessioncast_key *key) {
    return memcmp(&row->key, key, sizeof *key) == 0;
}

uint32_t sessioncast_slots(uint32_t capacity) {
    return capacity < SESSIONCAST_SLOTS ? capacity : SESSIONCAST_SLOTS;
}

uint32_t sessioncast_slot(const sessioncast_key *key, uint32_t step, uint32_t capacity) {
    uint64_t hash = (key->role + golden_ratio) * golden_ratio;
    hash = ((hash >> HASH_SHIFT) ^ hash ^ key->model) * golden_ratio;
    hash = ((hash >> HASH_SHIFT) ^ hash ^ (key->width * SESSIONCAST_SLOTS + key->size)) * golden_ratio;
    return ((hash >> HASH_SHIFT) + step) % capacity;
}
