#include "lib/fmt/wsframe/src/wsframe_sha1.h"

#include <string.h>

enum {
    WSFRAME_SHA1_ROUNDS = 80,
    WSFRAME_SHA1_WORDS = 16,
    WSFRAME_SHA1_PAD_OFFSET = 56,
    WSFRAME_SHA1_ROUND_ONE_END = 20,
    WSFRAME_SHA1_ROUND_TWO_END = 40,
    WSFRAME_SHA1_ROUND_THREE_END = 60,
    WSFRAME_SHA1_BYTE_MASK = 0xFF,
    WSFRAME_SHA1_BITS_PER_BYTE = 8
};

static uint32_t sha1_rotl(uint32_t value, uint32_t bits) {
    return (value << bits) | (value >> (32u - bits));
}

static uint32_t sha1_load_be32(const uint8_t *bytes) {
    return ((uint32_t)bytes[0] << 24u) | ((uint32_t)bytes[1] << 16u) | ((uint32_t)bytes[2] << 8u) | (uint32_t)bytes[3];
}

static void sha1_store_be32(uint8_t *out, uint32_t value) {
    out[0] = (uint8_t)((value >> 24u) & WSFRAME_SHA1_BYTE_MASK);
    out[1] = (uint8_t)((value >> 16u) & WSFRAME_SHA1_BYTE_MASK);
    out[2] = (uint8_t)((value >> 8u) & WSFRAME_SHA1_BYTE_MASK);
    out[3] = (uint8_t)(value & WSFRAME_SHA1_BYTE_MASK);
}

static uint32_t sha1_schedule(uint32_t words[WSFRAME_SHA1_WORDS], uint32_t round) {
    uint32_t slot = round & 15u;
    if (round >= WSFRAME_SHA1_WORDS) {
        uint32_t mixed = words[(slot + 13u) & 15u] ^ words[(slot + 8u) & 15u] ^ words[(slot + 2u) & 15u] ^ words[slot];
        words[slot] = sha1_rotl(mixed, 1u);
    }
    return words[slot];
}

static uint32_t sha1_mix(const uint32_t lanes[5], uint32_t round, uint32_t *constant) {
    if (round < WSFRAME_SHA1_ROUND_ONE_END) {
        *constant = 0x5A827999u;
        return (lanes[1] & lanes[2]) | ((~lanes[1]) & lanes[3]);
    }
    if (round < WSFRAME_SHA1_ROUND_TWO_END) {
        *constant = 0x6ED9EBA1u;
        return lanes[1] ^ lanes[2] ^ lanes[3];
    }
    if (round < WSFRAME_SHA1_ROUND_THREE_END) {
        *constant = 0x8F1BBCDCu;
        return (lanes[1] & lanes[2]) | (lanes[1] & lanes[3]) | (lanes[2] & lanes[3]);
    }
    *constant = 0xCA62C1D6u;
    return lanes[1] ^ lanes[2] ^ lanes[3];
}

static void sha1_round_step(uint32_t lanes[5], uint32_t words[WSFRAME_SHA1_WORDS], uint32_t round) {
    uint32_t constant = 0u;
    uint32_t mixed = sha1_mix(lanes, round, &constant);
    uint32_t next = sha1_rotl(lanes[0], 5u) + mixed + lanes[4] + constant + sha1_schedule(words, round);
    lanes[4] = lanes[3];
    lanes[3] = lanes[2];
    lanes[2] = sha1_rotl(lanes[1], 30u);
    lanes[1] = lanes[0];
    lanes[0] = next;
}

static void sha1_block(wsframe_sha1_state *state, const uint8_t block[WSFRAME_SHA1_BLOCK_BYTES]) {
    uint32_t words[WSFRAME_SHA1_WORDS];
    uint32_t lanes[5];
    for (uint32_t index = 0u; index < WSFRAME_SHA1_WORDS; index++) {
        words[index] = sha1_load_be32(block + (size_t)index * 4u);
    }
    memcpy(lanes, state->digest, sizeof lanes);
    for (uint32_t round = 0u; round < WSFRAME_SHA1_ROUNDS; round++) {
        sha1_round_step(lanes, words, round);
    }
    for (uint32_t index = 0u; index < 5u; index++) {
        state->digest[index] += lanes[index];
    }
}

void wsframe_sha1_init(wsframe_sha1_state *state) {
    state->digest[0] = 0x67452301u;
    state->digest[1] = 0xEFCDAB89u;
    state->digest[2] = 0x98BADCFEu;
    state->digest[3] = 0x10325476u;
    state->digest[4] = 0xC3D2E1F0u;
    state->total_bytes = 0u;
    state->block_len = 0u;
    memset(state->block, 0, sizeof state->block);
}

void wsframe_sha1_update(wsframe_sha1_state *state, const uint8_t *data, size_t len) {
    size_t offset = 0u;
    state->total_bytes += (uint64_t)len;
    while (offset < len) {
        size_t space = WSFRAME_SHA1_BLOCK_BYTES - state->block_len;
        size_t take = len - offset < space ? len - offset : space;
        memcpy(state->block + state->block_len, data + offset, take);
        state->block_len += take;
        offset += take;
        if (state->block_len == WSFRAME_SHA1_BLOCK_BYTES) {
            sha1_block(state, state->block);
            state->block_len = 0u;
        }
    }
}

void wsframe_sha1_finish(wsframe_sha1_state *state, uint8_t out[WSFRAME_SHA1_DIGEST_BYTES]) {
    uint64_t total_bits = state->total_bytes * WSFRAME_SHA1_BITS_PER_BYTE;
    state->block[state->block_len++] = 0x80u;
    if (state->block_len > WSFRAME_SHA1_PAD_OFFSET) {
        memset(state->block + state->block_len, 0, WSFRAME_SHA1_BLOCK_BYTES - state->block_len);
        sha1_block(state, state->block);
        state->block_len = 0u;
    }
    memset(state->block + state->block_len, 0, WSFRAME_SHA1_PAD_OFFSET - state->block_len);
    sha1_store_be32(state->block + WSFRAME_SHA1_PAD_OFFSET, (uint32_t)(total_bits >> 32u));
    sha1_store_be32(state->block + WSFRAME_SHA1_PAD_OFFSET + 4u, (uint32_t)(total_bits & 0xFFFFFFFFu));
    sha1_block(state, state->block);
    for (uint32_t index = 0u; index < 5u; index++) {
        sha1_store_be32(out + (size_t)index * 4u, state->digest[index]);
    }
}
