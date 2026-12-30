#include "lib/base/core/bytes.h"
#include "lib/fmt/inflate/src/inflate_internal.h"

void inflate_bits_init(inflate_bits *bits, const uint8_t *input, size_t length) {
    bits->input = input;
    bits->length = length;
    bits->position = 0;
    bits->held = 0;
    bits->held_bits = 0;
}

static bool inflate_bits_refill(inflate_bits *bits, uint32_t need) {
    while (bits->held_bits < need) {
        if (bits->position >= bits->length) {
            return false;
        }
        uint32_t next_byte = bits->input[bits->position];
        bits->held |= next_byte << bits->held_bits;
        bits->position++;
        bits->held_bits += CORE_BITS_OF_BYTE;
    }
    return true;
}

inflate_rc inflate_bits_read(inflate_bits *bits, uint32_t count, uint32_t *value) {
    if (!inflate_bits_refill(bits, count)) {
        return INFLATE_TRUNCATED;
    }
    uint32_t mask = (1u << count) - 1u;
    *value = bits->held & mask;
    bits->held >>= count;
    bits->held_bits -= count;
    return INFLATE_OK;
}

void inflate_bits_align(inflate_bits *bits) {
    uint32_t discard = bits->held_bits % CORE_BITS_OF_BYTE;
    bits->held >>= discard;
    bits->held_bits -= discard;
}
