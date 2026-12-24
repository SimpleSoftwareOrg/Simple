#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "tools/lake/usage/seen/usage_seen.h"

enum {
    USAGE_SEEN_KEY_BYTES = 8,
    USAGE_SEEN_DIGEST_BYTES = 4,
    USAGE_SEEN_NUMBERS_BYTES = 1 + USAGE_KINDS * 8,
    USAGE_SEEN_BYTE_BITS = 8
};

bool usage_seen_start(usage_seen *seen) {
    if (seen == NULL || seen->keys == NULL || seen->digests == NULL) return false;
    if (seen->slots == 0 || (seen->slots & (seen->slots - 1u)) != 0) return false;
    if (seen->capacity == 0 || seen->capacity >= seen->slots) return false;
    memset(seen->keys, 0, seen->slots * sizeof seen->keys[0]);
    memset(seen->digests, 0, seen->slots * sizeof seen->digests[0]);
    seen->count = 0;
    return true;
}

static uint64_t number_of(const uint8_t *bytes, uint32_t count) {
    uint64_t number = 0;
    uint32_t index;
    for (index = 0; index < count; index++) number = (number << USAGE_SEEN_BYTE_BITS) | bytes[index];
    return number;
}

static bool key_of(const usage_answer *answer, uint64_t *key) {
    uint8_t text[1 + USAGE_TEXT_BYTES];
    uint8_t hash[SHA256_BYTES];
    const char *end = memchr(answer->answer_id, '\0', sizeof answer->answer_id);
    size_t length = end == NULL ? 0 : (size_t)(end - answer->answer_id);
    if (length == 0 || answer->harness == 0) return false;
    text[0] = answer->harness;
    memcpy(text + 1, answer->answer_id, length);
    if (!sha256_of(text, 1 + length, hash)) return false;
    *key = number_of(hash, USAGE_SEEN_KEY_BYTES);
    if (*key == 0) *key = 1;
    return true;
}

static bool digest_of(const usage_answer *answer, uint32_t *digest) {
    uint8_t numbers[USAGE_SEEN_NUMBERS_BYTES];
    uint8_t hash[SHA256_BYTES];
    uint32_t place = 0;
    uint32_t kind;
    uint32_t shift;
    numbers[place++] = answer->known;
    for (kind = 0; kind < USAGE_KINDS; kind++) {
        for (shift = 0; shift < 64; shift += USAGE_SEEN_BYTE_BITS) {
            numbers[place++] = (uint8_t)(answer->tokens[kind] >> shift);
        }
    }
    if (!sha256_of(numbers, sizeof numbers, hash)) return false;
    *digest = (uint32_t)number_of(hash, USAGE_SEEN_DIGEST_BYTES);
    return true;
}

static uint32_t slot_of(const usage_seen *seen, uint64_t key) {
    uint32_t mask = seen->slots - 1u;
    uint32_t slot = (uint32_t)key & mask;
    while (seen->keys[slot] != 0 && seen->keys[slot] != key) slot = (slot + 1u) & mask;
    return slot;
}

usage_seen_rc usage_seen_add(usage_seen *seen, const usage_answer *answer) {
    uint64_t key = 0;
    uint32_t digest = 0;
    uint32_t slot;
    if (!key_of(answer, &key) || !digest_of(answer, &digest)) return USAGE_SEEN_INVALID;
    slot = slot_of(seen, key);
    if (seen->keys[slot] == key) return seen->digests[slot] == digest ? USAGE_SEEN_REPEAT : USAGE_SEEN_DIFFERENT;
    if (seen->count >= seen->capacity) return USAGE_SEEN_FULL;
    seen->keys[slot] = key;
    seen->digests[slot] = digest;
    seen->count++;
    return USAGE_SEEN_NEW;
}
