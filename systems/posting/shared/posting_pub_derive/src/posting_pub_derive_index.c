#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

uint32_t posting_pub_safe_count(uint32_t raw_count, uint32_t cap) {
    return raw_count > cap ? cap : raw_count;
}

bool posting_pub_slot_valid(const publications_record *records, uint32_t count, size_t slot) {
    if (records == NULL || slot >= (size_t)count) return false;
    return records[slot].state >= POSTING_PUB_DERIVE_DUE_STATE &&
           records[slot].state <= POSTING_PUB_DERIVE_WAITS_PERSON_STATE;
}

static uint64_t posting_pub_prefix_of(const uint8_t ident[POSTING_PUB_DERIVE_ID_BYTES]) {
    uint64_t prefix = 0;
    memcpy(&prefix, ident, sizeof prefix);
    return prefix;
}

static uint32_t find_indexed(const publications_record *records, const uint16_t *index, uint32_t count,
                             const uint8_t pub_id[POSTING_PUB_DERIVE_ID_BYTES]) {
    uint32_t start = publications_hash_slot(pub_id, POSTING_PUB_DERIVE_INDEX_SLOTS - 1u);
    for (uint32_t step = 0; step < POSTING_PUB_DERIVE_INDEX_SLOTS; step++) {
        uint16_t entry = index[(start + step) & (POSTING_PUB_DERIVE_INDEX_SLOTS - 1u)];
        uint32_t slot;
        if (entry == 0) return POSTING_PUB_DERIVE_NO_SLOT;
        slot = (uint32_t)entry - 1u;
        if (posting_pub_slot_valid(records, count, slot) &&
            memcmp(records[slot].pub_id, pub_id, POSTING_PUB_DERIVE_ID_BYTES) == 0) return slot;
    }
    return POSTING_PUB_DERIVE_NO_SLOT;
}

uint32_t posting_pub_find_slot(const publications_record *records, const uint16_t *index, uint32_t count,
                               const uint8_t pub_id[POSTING_PUB_DERIVE_ID_BYTES]) {
    uint64_t wanted;
    uint32_t found;
    if (records == NULL || index == NULL || pub_id == NULL) return POSTING_PUB_DERIVE_NO_SLOT;
    found = find_indexed(records, index, count, pub_id);
    if (found != POSTING_PUB_DERIVE_NO_SLOT) return found;
    wanted = posting_pub_prefix_of(pub_id);
    for (uint32_t slot = 0; slot < count; slot++) {
        if (posting_pub_prefix_of(records[slot].pub_id) != wanted || !posting_pub_slot_valid(records, count, slot)) continue;
        if (memcmp(records[slot].pub_id, pub_id, POSTING_PUB_DERIVE_ID_BYTES) == 0) return slot;
    }
    return POSTING_PUB_DERIVE_NO_SLOT;
}

static uint16_t to_slot_entry(uint32_t slot) {
    uint32_t value = slot + 1u;
    uint16_t entry;
    memcpy(&entry, &value, sizeof entry);
    return entry;
}

bool posting_pub_index_insert(uint16_t *index, const uint8_t pub_id[POSTING_PUB_DERIVE_ID_BYTES], uint32_t slot) {
    uint32_t start;
    if (index == NULL || pub_id == NULL || slot >= POSTING_PUB_DERIVE_CAP) return false;
    start = publications_hash_slot(pub_id, POSTING_PUB_DERIVE_INDEX_SLOTS - 1u);
    for (uint32_t step = 0; step < POSTING_PUB_DERIVE_INDEX_SLOTS; step++) {
        uint32_t probe = (start + step) & (POSTING_PUB_DERIVE_INDEX_SLOTS - 1u);
        if (index[probe] == 0) {
            index[probe] = to_slot_entry(slot);
            return true;
        }
    }
    return false;
}
