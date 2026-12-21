#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

static const uint32_t POSTING_PUB_DERIVE_HASH_OFFSET = 2166136261u;
static const uint32_t POSTING_PUB_DERIVE_HASH_PRIME = 16777619u;

bool publications_all_zero(const void *bytes, size_t count) {
    const unsigned char *place = bytes;
    for (size_t index = 0; index < count; index++) {
        if (place[index] != 0) return false;
    }
    return true;
}

static uint8_t posting_pub_derive_low_byte(uint32_t value) {
    uint32_t masked = value & 0xFFu;
    uint8_t byte;
    memcpy(&byte, &masked, sizeof byte);
    return byte;
}

bool publications_key(const uint8_t post_id[POSTING_PUB_DERIVE_ID_BYTES], uint32_t revision, uint8_t channel,
                      uint8_t out_key[POSTING_PUB_DERIVE_ID_BYTES]) {
    uint8_t input[POSTING_PUB_DERIVE_KEY_INPUT_BYTES];
    uint8_t digest[SHA256_BYTES];
    if (post_id == NULL || out_key == NULL || channel == 0 ||
        channel > POSTING_PUB_DERIVE_CHANNELS_MAX) return false;
    memcpy(input, post_id, POSTING_PUB_DERIVE_ID_BYTES);
    input[16] = posting_pub_derive_low_byte(revision);
    input[17] = posting_pub_derive_low_byte(revision >> 8);
    input[18] = posting_pub_derive_low_byte(revision >> 16);
    input[19] = posting_pub_derive_low_byte(revision >> 24);
    input[20] = channel;
    if (!sha256_of(input, sizeof input, digest)) return false;
    memcpy(out_key, digest, POSTING_PUB_DERIVE_ID_BYTES);
    return true;
}

bool posting_pub_key_matches(const uint8_t expected[POSTING_PUB_DERIVE_ID_BYTES],
                             const uint8_t post_id[POSTING_PUB_DERIVE_ID_BYTES], uint32_t revision, uint8_t channel) {
    uint8_t computed[POSTING_PUB_DERIVE_ID_BYTES];
    if (expected == NULL || post_id == NULL) return false;
    if (!publications_key(post_id, revision, channel, computed)) return false;
    return memcmp(expected, computed, POSTING_PUB_DERIVE_ID_BYTES) == 0;
}

uint32_t publications_hash_slot(const uint8_t pub_id[POSTING_PUB_DERIVE_ID_BYTES], uint32_t mask) {
    uint32_t hash = POSTING_PUB_DERIVE_HASH_OFFSET;
    for (size_t index = 0; index < POSTING_PUB_DERIVE_ID_BYTES; index++) {
        hash = (hash ^ pub_id[index]) * POSTING_PUB_DERIVE_HASH_PRIME;
    }
    return hash & mask;
}
