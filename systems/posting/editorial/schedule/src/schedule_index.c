#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/units.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "systems/posting/editorial/schedule/src/schedule_internal.h"

static const uint32_t HASH_OFFSET = 2166136261u;
static const uint32_t HASH_PRIME = 16777619u;

bool schedule_is_zero(const void *bytes, size_t count) {
    const unsigned char *place = bytes;
    for (size_t index = 0; index < count; index++) {
        if (place[index] != 0) return false;
    }
    return true;
}

void schedule_bump(uint32_t *counter) {
    if (*counter < UINT32_MAX) *counter += 1u;
}

uint32_t schedule_safe_post_count(const schedule_state *state) {
    if (state == NULL) return 0;
    return state->post_count > SCHEDULE_POSTS_CAP ? SCHEDULE_POSTS_CAP : state->post_count;
}

uint32_t schedule_safe_fired_count(const schedule_state *state) {
    if (state == NULL) return 0;
    return state->fired_count > SCHEDULE_FIRED_CAP ? SCHEDULE_FIRED_CAP : state->fired_count;
}

uint64_t schedule_utc_diff(int64_t later, int64_t earlier) {
    uint64_t high = 0;
    uint64_t low = 0;
    memcpy(&high, &later, sizeof high);
    memcpy(&low, &earlier, sizeof low);
    return high - low;
}

int64_t schedule_time_us_to_utc(int64_t time_us) {
    int64_t seconds = time_us / CORE_MICROS_PER_SECOND;
    if (time_us < 0 && (time_us % CORE_MICROS_PER_SECOND) != 0) {
        seconds -= 1;
    }
    return seconds;
}

uint32_t schedule_clamp_wait(uint64_t diff_s) {
    uint32_t result = diff_s > EDITORIAL_SOON_S ? CLOCKWAKE_DATA_MAX_S : EDITORIAL_SOON_WAIT_MAX_S;
    if (diff_s == 0) return 1u;
    if (diff_s < result) memcpy(&result, &diff_s, sizeof result);
    return result;
}

static uint32_t hash_key(const uint8_t key[EDITORIAL_ID_BYTES], uint32_t mask) {
    uint32_t hash = HASH_OFFSET;
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        hash = (hash ^ key[index]) * HASH_PRIME;
    }
    return hash & mask;
}

static uint16_t encode_slot(uint32_t slot) {
    uint32_t value = slot + 1u;
    uint16_t encoded = 0;
    memcpy(&encoded, &value, sizeof encoded);
    return encoded;
}

static uint32_t scan_post_index(const schedule_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t count = schedule_safe_post_count(state);
    uint32_t start = hash_key(post_id, SCHEDULE_INDEX_SLOTS - 1u);
    for (uint32_t step = 0; step < SCHEDULE_INDEX_SLOTS; step++) {
        uint32_t probe = (start + step) & (SCHEDULE_INDEX_SLOTS - 1u);
        uint16_t entry = state->post_index[probe];
        uint32_t slot;
        if (entry == 0) return SCHEDULE_NO_SLOT;
        slot = (uint32_t)entry - 1u;
        if (slot < count && memcmp(state->entries[slot].post_id, post_id, EDITORIAL_ID_BYTES) == 0) {
            return slot;
        }
    }
    return SCHEDULE_NO_SLOT;
}

uint32_t schedule_find_post_slot(const schedule_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t found;
    uint32_t count;
    if (state == NULL || post_id == NULL) return SCHEDULE_NO_SLOT;
    found = scan_post_index(state, post_id);
    if (found != SCHEDULE_NO_SLOT) return found;
    count = schedule_safe_post_count(state);
    for (uint32_t slot = 0; slot < count; slot++) {
        if (memcmp(state->entries[slot].post_id, post_id, EDITORIAL_ID_BYTES) == 0) {
            return slot;
        }
    }
    return SCHEDULE_NO_SLOT;
}

bool schedule_insert_post_index(schedule_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t slot) {
    uint32_t start;
    if (state == NULL || post_id == NULL || slot >= SCHEDULE_POSTS_CAP) return false;
    start = hash_key(post_id, SCHEDULE_INDEX_SLOTS - 1u);
    for (uint32_t step = 0; step < SCHEDULE_INDEX_SLOTS; step++) {
        uint32_t probe = (start + step) & (SCHEDULE_INDEX_SLOTS - 1u);
        if (state->post_index[probe] == 0) {
            state->post_index[probe] = encode_slot(slot);
            return true;
        }
    }
    return false;
}

static uint32_t scan_fired_index(const schedule_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint32_t count = schedule_safe_fired_count(state);
    uint32_t start = hash_key(pub_id, SCHEDULE_FIRED_INDEX_SLOTS - 1u);
    for (uint32_t step = 0; step < SCHEDULE_FIRED_INDEX_SLOTS; step++) {
        uint32_t probe = (start + step) & (SCHEDULE_FIRED_INDEX_SLOTS - 1u);
        uint16_t entry = state->fired_index[probe];
        uint32_t slot;
        if (entry == 0) return SCHEDULE_NO_SLOT;
        slot = (uint32_t)entry - 1u;
        if (slot < count && memcmp(state->fired_ids[slot], pub_id, EDITORIAL_ID_BYTES) == 0) {
            return slot;
        }
    }
    return SCHEDULE_NO_SLOT;
}

uint32_t schedule_find_fired_slot(const schedule_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint32_t found;
    uint32_t count;
    if (state == NULL || pub_id == NULL) return SCHEDULE_NO_SLOT;
    found = scan_fired_index(state, pub_id);
    if (found != SCHEDULE_NO_SLOT) return found;
    count = schedule_safe_fired_count(state);
    for (uint32_t slot = 0; slot < count; slot++) {
        if (memcmp(state->fired_ids[slot], pub_id, EDITORIAL_ID_BYTES) == 0) {
            return slot;
        }
    }
    return SCHEDULE_NO_SLOT;
}

static bool insert_fired_index(schedule_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint32_t slot) {
    uint32_t start = hash_key(pub_id, SCHEDULE_FIRED_INDEX_SLOTS - 1u);
    for (uint32_t step = 0; step < SCHEDULE_FIRED_INDEX_SLOTS; step++) {
        uint32_t probe = (start + step) & (SCHEDULE_FIRED_INDEX_SLOTS - 1u);
        if (state->fired_index[probe] == 0) {
            state->fired_index[probe] = encode_slot(slot);
            return true;
        }
    }
    return false;
}

bool schedule_insert_fired(schedule_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot;
    if (state == NULL || pub_id == NULL) return false;
    if (schedule_find_fired_slot(state, pub_id) != SCHEDULE_NO_SLOT) return true;
    slot = schedule_safe_fired_count(state);
    if (slot >= SCHEDULE_FIRED_CAP) return false;
    memcpy(state->fired_ids[slot], pub_id, EDITORIAL_ID_BYTES);
    state->fired_count = slot + 1u;
    (void)insert_fired_index(state, pub_id, slot);
    return true;
}
