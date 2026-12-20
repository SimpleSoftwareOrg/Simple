#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/publications/src/publications_glue.h"

static const uint32_t HASH_OFFSET = 2166136261u;
static const uint32_t HASH_PRIME = 16777619u;

bool publications_all_zero(const void *bytes, size_t count) {
    const unsigned char *place = bytes;
    for (size_t index = 0; index < count; index++) {
        if (place[index] != 0) return false;
    }
    return true;
}

uint32_t publications_safe_count(const publications_book *book) {
    if (book == NULL) return 0;
    return book->count > PUBLICATIONS_CAP ? PUBLICATIONS_CAP : book->count;
}

bool publications_slot_valid(const publications_book *book, size_t slot) {
    if (book == NULL || slot >= publications_safe_count(book)) return false;
    return book->records[slot].state >= EDITORIAL_PUB_DUE_STATE &&
           book->records[slot].state <= EDITORIAL_PUB_WAITS_PERSON_STATE;
}

static uint8_t low_byte(uint32_t value) {
    uint32_t masked = value & 0xFFu;
    uint8_t byte;
    memcpy(&byte, &masked, sizeof byte);
    return byte;
}

bool publications_key(const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t revision, uint8_t channel,
                      uint8_t out_key[EDITORIAL_ID_BYTES]) {
    uint8_t input[PUBLICATIONS_KEY_INPUT_BYTES];
    uint8_t digest[SHA256_BYTES];
    if (post_id == NULL || out_key == NULL) return false;
    if (channel == 0 || channel > EDITORIAL_CHANNELS_MAX) return false;
    memcpy(input, post_id, EDITORIAL_ID_BYTES);
    input[16] = low_byte(revision);
    input[17] = low_byte(revision >> 8);
    input[18] = low_byte(revision >> 16);
    input[19] = low_byte(revision >> 24);
    input[20] = channel;
    if (!sha256_of(input, sizeof input, digest)) return false;
    memcpy(out_key, digest, EDITORIAL_ID_BYTES);
    return true;
}

bool publications_key_matches(const editorial_pub_due *event, uint8_t out_key[EDITORIAL_ID_BYTES]) {
    if (event == NULL || out_key == NULL) return false;
    if (!publications_key(event->post_id, event->revision, event->channel, out_key)) return false;
    return memcmp(event->pub_id, out_key, EDITORIAL_ID_BYTES) == 0;
}

static uint32_t hash_key(const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint32_t hash = HASH_OFFSET;
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        hash = (hash ^ pub_id[index]) * HASH_PRIME;
    }
    return hash & (PUBLICATIONS_INDEX_SLOTS - 1u);
}

static uint32_t find_indexed(const publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint32_t start = hash_key(pub_id);
    for (uint32_t step = 0; step < PUBLICATIONS_INDEX_SLOTS; step++) {
        uint32_t probe = (start + step) & (PUBLICATIONS_INDEX_SLOTS - 1u);
        uint16_t entry = book->index[probe];
        uint32_t slot;
        if (entry == 0) return PUBLICATIONS_NO_SLOT;
        slot = (uint32_t)entry - 1u;
        if (publications_slot_valid(book, slot) && memcmp(book->records[slot].pub_id, pub_id, EDITORIAL_ID_BYTES) == 0) {
            return slot;
        }
    }
    return PUBLICATIONS_NO_SLOT;
}

uint32_t publications_find_slot(const publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint32_t found;
    uint32_t count;
    if (book == NULL || pub_id == NULL) return PUBLICATIONS_NO_SLOT;
    found = find_indexed(book, pub_id);
    if (found != PUBLICATIONS_NO_SLOT) return found;
    count = publications_safe_count(book);
    for (uint32_t slot = 0; slot < count; slot++) {
        if (publications_slot_valid(book, slot) && memcmp(book->records[slot].pub_id, pub_id, EDITORIAL_ID_BYTES) == 0) {
            return slot;
        }
    }
    return PUBLICATIONS_NO_SLOT;
}

static uint16_t to_slot_entry(uint32_t slot) {
    uint32_t value = slot + 1u;
    uint16_t entry;
    memcpy(&entry, &value, sizeof entry);
    return entry;
}

bool publications_index_insert(publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint32_t slot) {
    uint32_t start;
    if (book == NULL || pub_id == NULL || slot >= PUBLICATIONS_CAP) return false;
    start = hash_key(pub_id);
    for (uint32_t step = 0; step < PUBLICATIONS_INDEX_SLOTS; step++) {
        uint32_t probe = (start + step) & (PUBLICATIONS_INDEX_SLOTS - 1u);
        if (book->index[probe] == 0) {
            book->index[probe] = to_slot_entry(slot);
            return true;
        }
    }
    return false;
}
