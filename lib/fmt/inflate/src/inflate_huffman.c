#include "lib/base/core/narrow.h"
#include "lib/fmt/inflate/src/inflate_internal.h"

static inflate_rc huffman_count_lengths(const uint8_t *lengths, uint32_t symbol_count, uint32_t *counts,
                                        uint32_t *max_length) {
    if (symbol_count > INFLATE_LITERAL_SYMBOLS_MAX) {
        return INFLATE_BAD_CODE;
    }
    for (uint32_t length = 0; length <= INFLATE_MAX_CODE_BITS; length++) {
        counts[length] = 0;
    }
    *max_length = 0;
    for (uint32_t symbol = 0; symbol < symbol_count; symbol++) {
        uint32_t length = lengths[symbol];
        if (length > INFLATE_MAX_CODE_BITS) {
            return INFLATE_BAD_CODE;
        }
        counts[length]++;
        if (length > *max_length) {
            *max_length = length;
        }
    }
    return INFLATE_OK;
}

static bool huffman_incomplete_allowed(inflate_tree_kind kind, uint32_t max_length) {
    if (kind == INFLATE_TREE_DISTANCE && max_length == 0) {
        return true;
    }
    return kind != INFLATE_TREE_CODE_LENGTH && max_length == 1;
}

static inflate_rc huffman_check_counts(const uint32_t *counts, inflate_tree_kind kind, uint32_t max_length) {
    uint32_t left = 1;
    for (uint32_t length = 1; length <= INFLATE_MAX_CODE_BITS; length++) {
        left <<= 1;
        if (counts[length] > left) {
            return INFLATE_BAD_CODE;
        }
        left -= counts[length];
    }
    if (left == 0 || huffman_incomplete_allowed(kind, max_length)) {
        return INFLATE_OK;
    }
    return INFLATE_BAD_CODE;
}

static inflate_rc huffman_assign_symbols(inflate_huffman *table, const uint8_t *lengths, uint32_t symbol_count,
                                         const uint32_t *counts) {
    uint32_t offsets[INFLATE_MAX_CODE_BITS + 1] = {0};
    uint32_t next = 0;
    for (uint32_t length = 1; length <= INFLATE_MAX_CODE_BITS; length++) {
        offsets[length] = next;
        next += counts[length];
        table->counts[length] = core_at_most_u16(counts[length], INFLATE_LITERAL_SYMBOLS_MAX);
    }
    for (uint32_t symbol = 0; symbol < symbol_count; symbol++) {
        uint32_t length = lengths[symbol];
        uint16_t narrowed = 0;
        if (length == 0) continue;
        if (symbol >= INFLATE_LITERAL_SYMBOLS_MAX || !core_narrow_u16(symbol, &narrowed)) return INFLATE_BAD_CODE;
        table->symbols[offsets[length]] = narrowed;
        offsets[length]++;
    }
    return INFLATE_OK;
}

inflate_rc inflate_huffman_build(inflate_huffman *table, const uint8_t *lengths, uint32_t symbol_count,
                                 inflate_tree_kind kind) {
    uint32_t counts[INFLATE_MAX_CODE_BITS + 1] = {0};
    uint32_t max_length = 0;
    inflate_rc status = huffman_count_lengths(lengths, symbol_count, counts, &max_length);
    if (status != INFLATE_OK) {
        return status;
    }
    status = huffman_check_counts(counts, kind, max_length);
    if (status != INFLATE_OK) {
        return status;
    }
    status = huffman_assign_symbols(table, lengths, symbol_count, counts);
    if (status != INFLATE_OK) {
        return status;
    }
    table->counts[0] = core_at_most_u16(max_length, INFLATE_MAX_CODE_BITS);
    return INFLATE_OK;
}

inflate_rc inflate_huffman_decode(const inflate_huffman *table, inflate_bits *bits, uint32_t *symbol) {
    uint32_t code = 0, first = 0, index = 0, bit = 0;
    for (uint32_t length = 1; length <= table->counts[0]; length++) {
        inflate_rc status = inflate_bits_read(bits, 1, &bit);
        if (status != INFLATE_OK) {
            return status;
        }
        code |= bit;
        uint32_t count = table->counts[length];
        if (code - first < count) {
            *symbol = table->symbols[index + (code - first)];
            return INFLATE_OK;
        }
        index += count;
        first = (first + count) << 1;
        code <<= 1;
    }
    return INFLATE_BAD_CODE;
}
