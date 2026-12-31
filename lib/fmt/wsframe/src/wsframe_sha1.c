#include "lib/fmt/wsframe/src/wsframe_sha1.h"

#include <string.h>

#include "lib/base/core/bytes.h"

enum {
    WSFRAME_SHA1_ROUNDS = 80,
    WSFRAME_SHA1_WORDS = 16,
    WSFRAME_SHA1_WORD_MASK = WSFRAME_SHA1_WORDS - 1,
    WSFRAME_SHA1_RING_LAST = 13,
    WSFRAME_SHA1_RING_MID = 8,
    WSFRAME_SHA1_RING_EARLY = 2,
    WSFRAME_SHA1_PAD_OFFSET = 56,
    WSFRAME_SHA1_PAD_MARKER = 0x80,
    WSFRAME_SHA1_ROUND_ONE_END = 20,
    WSFRAME_SHA1_ROUND_TWO_END = 40,
    WSFRAME_SHA1_ROUND_THREE_END = 60,
    WSFRAME_SHA1_MIX_ROTATE = 5,
    WSFRAME_SHA1_PARITY_ROTATE = 30
};

enum {
    WSFRAME_SHA1_LANE_A = 0,
    WSFRAME_SHA1_LANE_B = 1,
    WSFRAME_SHA1_LANE_C = 2,
    WSFRAME_SHA1_LANE_D = 3,
    WSFRAME_SHA1_LANE_E = 4,
    WSFRAME_SHA1_LANE_COUNT = 5
};

static const uint32_t WSFRAME_SHA1_KEY_CHOOSE = 0x5A827999u;
static const uint32_t WSFRAME_SHA1_KEY_PARITY_LOW = 0x6ED9EBA1u;
static const uint32_t WSFRAME_SHA1_KEY_MAJORITY = 0x8F1BBCDCu;
static const uint32_t WSFRAME_SHA1_KEY_PARITY_HIGH = 0xCA62C1D6u;

static const uint32_t WSFRAME_SHA1_INITIAL_DIGEST[WSFRAME_SHA1_LANE_COUNT] = {
    0x67452301u,
    0xEFCDAB89u,
    0x98BADCFEu,
    0x10325476u,
    0xC3D2E1F0u
};

static uint32_t sha1_rotl(uint32_t value, uint32_t bits) {
    return (value << bits) | (value >> (CORE_BITS_OF_32 - bits));
}

static uint32_t sha1_schedule(uint32_t words[WSFRAME_SHA1_WORDS], uint32_t round) {
    uint32_t slot = round & WSFRAME_SHA1_WORD_MASK;
    if (round >= WSFRAME_SHA1_WORDS) {
        uint32_t mixed = words[(slot + WSFRAME_SHA1_RING_LAST) & WSFRAME_SHA1_WORD_MASK] ^
                         words[(slot + WSFRAME_SHA1_RING_MID) & WSFRAME_SHA1_WORD_MASK] ^
                         words[(slot + WSFRAME_SHA1_RING_EARLY) & WSFRAME_SHA1_WORD_MASK] ^
                         words[slot];
        words[slot] = sha1_rotl(mixed, 1u);
    }
    return words[slot];
}

static uint32_t sha1_mix(const uint32_t lanes[WSFRAME_SHA1_LANE_COUNT], uint32_t round, uint32_t *constant) {
    uint32_t b = lanes[WSFRAME_SHA1_LANE_B];
    uint32_t c = lanes[WSFRAME_SHA1_LANE_C];
    uint32_t d = lanes[WSFRAME_SHA1_LANE_D];
    if (round < WSFRAME_SHA1_ROUND_ONE_END) {
        *constant = WSFRAME_SHA1_KEY_CHOOSE;
        return (b & c) | ((~b) & d);
    }
    if (round < WSFRAME_SHA1_ROUND_TWO_END) {
        *constant = WSFRAME_SHA1_KEY_PARITY_LOW;
        return b ^ c ^ d;
    }
    if (round < WSFRAME_SHA1_ROUND_THREE_END) {
        *constant = WSFRAME_SHA1_KEY_MAJORITY;
        return (b & c) | (b & d) | (c & d);
    }
    *constant = WSFRAME_SHA1_KEY_PARITY_HIGH;
    return b ^ c ^ d;
}

static void sha1_round_step(uint32_t lanes[WSFRAME_SHA1_LANE_COUNT], uint32_t words[WSFRAME_SHA1_WORDS], uint32_t round) {
    uint32_t constant = 0u;
    uint32_t mixed = sha1_mix(lanes, round, &constant);
    uint32_t next = sha1_rotl(lanes[WSFRAME_SHA1_LANE_A], WSFRAME_SHA1_MIX_ROTATE) + mixed + lanes[WSFRAME_SHA1_LANE_E] +
                    constant + sha1_schedule(words, round);
    lanes[WSFRAME_SHA1_LANE_E] = lanes[WSFRAME_SHA1_LANE_D];
    lanes[WSFRAME_SHA1_LANE_D] = lanes[WSFRAME_SHA1_LANE_C];
    lanes[WSFRAME_SHA1_LANE_C] = sha1_rotl(lanes[WSFRAME_SHA1_LANE_B], WSFRAME_SHA1_PARITY_ROTATE);
    lanes[WSFRAME_SHA1_LANE_B] = lanes[WSFRAME_SHA1_LANE_A];
    lanes[WSFRAME_SHA1_LANE_A] = next;
}

static void sha1_block(wsframe_sha1_state *state, const uint8_t block[WSFRAME_SHA1_BLOCK_BYTES]) {
    uint32_t words[WSFRAME_SHA1_WORDS];
    uint32_t lanes[WSFRAME_SHA1_LANE_COUNT];
    for (size_t index = 0u; index < WSFRAME_SHA1_WORDS; index++) {
        words[index] = core_load_be32(block + index * sizeof(uint32_t));
    }
    memcpy(lanes, state->digest, sizeof lanes);
    for (uint32_t round = 0u; round < WSFRAME_SHA1_ROUNDS; round++) {
        sha1_round_step(lanes, words, round);
    }
    for (size_t index = 0u; index < WSFRAME_SHA1_LANE_COUNT; index++) {
        state->digest[index] += lanes[index];
    }
}

void wsframe_sha1_init(wsframe_sha1_state *state) {
    memcpy(state->digest, WSFRAME_SHA1_INITIAL_DIGEST, sizeof state->digest);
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
    uint64_t total_bits = state->total_bytes * CORE_BITS_OF_BYTE;
    state->block[state->block_len] = WSFRAME_SHA1_PAD_MARKER;
    state->block_len++;
    if (state->block_len > WSFRAME_SHA1_PAD_OFFSET) {
        memset(state->block + state->block_len, 0, WSFRAME_SHA1_BLOCK_BYTES - state->block_len);
        sha1_block(state, state->block);
        state->block_len = 0u;
    }
    memset(state->block + state->block_len, 0, WSFRAME_SHA1_PAD_OFFSET - state->block_len);
    core_store_be64(state->block + WSFRAME_SHA1_PAD_OFFSET, total_bits);
    sha1_block(state, state->block);
    for (size_t index = 0u; index < WSFRAME_SHA1_LANE_COUNT; index++) {
        core_store_be32(out + index * sizeof(uint32_t), state->digest[index]);
    }
}
