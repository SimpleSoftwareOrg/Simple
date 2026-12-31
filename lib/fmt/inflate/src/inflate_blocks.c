#include "lib/base/core/bytes.h"
#include "lib/fmt/inflate/src/inflate_internal.h"

/* The numbers of RFC 1951. */
enum {
    DEFLATE_HEADER_BITS = 3,
    DEFLATE_TYPE_MASK = 3,
    DEFLATE_TYPE_STORED = 0,
    DEFLATE_TYPE_FIXED = 1,
    DEFLATE_TYPE_DYNAMIC = 2,
    DEFLATE_HLIT_BITS = 5,
    DEFLATE_HLIT_LEAST = 257,
    DEFLATE_HDIST_BITS = 5,
    DEFLATE_HDIST_LEAST = 1,
    DEFLATE_HCLEN_BITS = 4,
    DEFLATE_HCLEN_LEAST = 4,
    DEFLATE_CODE_LENGTH_BITS = 3,
    DEFLATE_LITERAL_CODES_MAX = 286,
    DEFLATE_LENGTH_LAST = 15,
    DEFLATE_REPEAT_FIRST = 16,
    DEFLATE_REPEAT_LAST = 18,
    DEFLATE_END_OF_BLOCK = 256,
    DEFLATE_MATCH_FIRST = 257,
    DEFLATE_MATCH_LAST = 285,
    DEFLATE_DISTANCE_CODES = 30
};

static const uint16_t LENGTH_BASE_TABLE[29] = {
    3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
};

static const uint8_t LENGTH_EXTRA_BITS_TABLE[29] = {
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
};

static const uint16_t DISTANCE_BASE_TABLE[30] = {
    1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769,
    1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577
};

static const uint8_t DISTANCE_EXTRA_BITS_TABLE[30] = {
    0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
};

static const uint8_t CODE_LENGTH_ORDER[19] = {
    16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
};

static const uint8_t REPEAT_EXTRA_BITS[3] = {2, 3, 7};
static const uint8_t REPEAT_BASE[3] = {3, 3, 11};

static const uint8_t FIXED_LITERAL_LENGTHS[288] = {
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9,
    9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9,
    9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9,
    9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9,
    9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9,
    9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9,
    9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 8, 8, 8, 8, 8, 8, 8, 8
};

static const uint8_t FIXED_DISTANCE_LENGTHS[32] = {
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5
};

static inflate_rc inflate_codes_run(inflate_state *state, inflate_bits *bits, const inflate_request *request);

static inflate_rc inflate_block_stored_header(inflate_bits *bits, uint32_t *length) {
    inflate_bits_align(bits);
    uint32_t complement = 0;
    inflate_rc status = inflate_bits_read(bits, CORE_BITS_OF_16, length);
    if (status != INFLATE_OK) {
        return status;
    }
    status = inflate_bits_read(bits, CORE_BITS_OF_16, &complement);
    if (status != INFLATE_OK) {
        return status;
    }
    if (*length > INFLATE_STORED_BLOCK_MAX || (*length ^ UINT16_MAX) != complement) {
        return INFLATE_BAD_BLOCK;
    }
    return INFLATE_OK;
}

static inflate_rc inflate_block_stored_data(inflate_state *state, inflate_bits *bits,
                                            const inflate_request *request, uint32_t length) {
    for (uint32_t index = 0; index < length; index++) {
        uint32_t value = 0;
        inflate_rc status = inflate_bits_read(bits, CORE_BITS_OF_BYTE, &value);
        if (status != INFLATE_OK || value > UINT8_MAX) {
            return status != INFLATE_OK ? status : INFLATE_BAD_BLOCK;
        }
        status = inflate_emit_byte(state, request, value & UINT8_MAX);
        if (status != INFLATE_OK) {
            return status;
        }
    }
    return INFLATE_OK;
}

static inflate_rc inflate_block_stored(inflate_state *state, inflate_bits *bits,
                                       const inflate_request *request) {
    uint32_t length = 0;
    inflate_rc status = inflate_block_stored_header(bits, &length);
    if (status != INFLATE_OK) {
        return status;
    }
    return inflate_block_stored_data(state, bits, request, length);
}

static inflate_rc inflate_block_fixed(inflate_state *state, inflate_bits *bits, const inflate_request *request) {
    inflate_rc status = inflate_huffman_build(&state->literal, FIXED_LITERAL_LENGTHS, sizeof FIXED_LITERAL_LENGTHS, INFLATE_TREE_LITERAL);
    if (status != INFLATE_OK) {
        return status;
    }
    status = inflate_huffman_build(&state->distance, FIXED_DISTANCE_LENGTHS, sizeof FIXED_DISTANCE_LENGTHS, INFLATE_TREE_DISTANCE);
    if (status != INFLATE_OK) {
        return status;
    }
    return inflate_codes_run(state, bits, request);
}

static inflate_rc inflate_read_added(inflate_bits *bits, uint32_t width, uint32_t addend, uint32_t *value) {
    uint32_t raw = 0;
    inflate_rc status = inflate_bits_read(bits, width, &raw);
    if (status != INFLATE_OK) {
        return status;
    }
    *value = raw + addend;
    return INFLATE_OK;
}

static inflate_rc inflate_dynamic_counts(inflate_bits *bits, uint32_t *literal_count, uint32_t *distance_count,
                                         uint32_t *code_count) {
    inflate_rc status = inflate_read_added(bits, DEFLATE_HLIT_BITS, DEFLATE_HLIT_LEAST, literal_count);
    if (status != INFLATE_OK) {
        return status;
    }
    status = inflate_read_added(bits, DEFLATE_HDIST_BITS, DEFLATE_HDIST_LEAST, distance_count);
    if (status != INFLATE_OK) {
        return status;
    }
    status = inflate_read_added(bits, DEFLATE_HCLEN_BITS, DEFLATE_HCLEN_LEAST, code_count);
    if (status != INFLATE_OK) {
        return status;
    }
    if (*literal_count > DEFLATE_LITERAL_CODES_MAX || *distance_count > INFLATE_DISTANCE_SYMBOLS_MAX ||
        *code_count > INFLATE_CODE_LENGTH_SYMBOLS) {
        return INFLATE_BAD_CODE;
    }
    return INFLATE_OK;
}

static inflate_rc inflate_dynamic_code_table(inflate_state *state, inflate_bits *bits, uint32_t code_count) {
    uint8_t lengths[INFLATE_CODE_LENGTH_SYMBOLS] = {0};
    for (uint32_t index = 0; index < code_count; index++) {
        uint32_t value = 0;
        inflate_rc status = inflate_bits_read(bits, DEFLATE_CODE_LENGTH_BITS, &value);
        if (status != INFLATE_OK || value > UINT8_MAX) {
            return status != INFLATE_OK ? status : INFLATE_BAD_CODE;
        }
        lengths[CODE_LENGTH_ORDER[index]] = value & UINT8_MAX;
    }
    return inflate_huffman_build(&state->literal, lengths, INFLATE_CODE_LENGTH_SYMBOLS, INFLATE_TREE_CODE_LENGTH);
}

static inflate_rc lengths_fill(inflate_lengths_writer *writer, uint32_t repeat, uint8_t value) {
    if (writer->index > writer->total || repeat > writer->total - writer->index) {
        return INFLATE_BAD_CODE;
    }
    for (uint32_t count = 0; count < repeat; count++) {
        writer->lengths[writer->index] = value;
        writer->index++;
    }
    return INFLATE_OK;
}

static inflate_rc lengths_repeat(inflate_bits *bits, uint32_t symbol, inflate_lengths_writer *writer) {
    uint32_t which = symbol - DEFLATE_REPEAT_FIRST;
    uint32_t extra = 0;
    inflate_rc status = inflate_bits_read(bits, REPEAT_EXTRA_BITS[which], &extra);
    if (status != INFLATE_OK) {
        return status;
    }
    uint8_t value = 0;
    if (which == 0u) {
        if (writer->index == 0u) {
            return INFLATE_BAD_CODE;
        }
        value = writer->lengths[writer->index - 1u];
    }
    return lengths_fill(writer, extra + REPEAT_BASE[which], value);
}

static inflate_rc lengths_put(inflate_bits *bits, uint32_t symbol, inflate_lengths_writer *writer) {
    if (symbol <= DEFLATE_LENGTH_LAST) {
        return lengths_fill(writer, 1u, symbol & UINT8_MAX);
    }
    if (symbol <= DEFLATE_REPEAT_LAST) {
        return lengths_repeat(bits, symbol, writer);
    }
    return INFLATE_BAD_CODE;
}

static inflate_rc inflate_dynamic_lengths(inflate_bits *bits, const inflate_huffman *table,
                                          inflate_lengths_writer *writer) {
    while (writer->index < writer->total) {
        uint32_t symbol = 0;
        inflate_rc status = inflate_huffman_decode(table, bits, &symbol);
        if (status != INFLATE_OK) {
            return status;
        }
        status = lengths_put(bits, symbol, writer);
        if (status != INFLATE_OK) {
            return status;
        }
    }
    return INFLATE_OK;
}

static inflate_rc inflate_dynamic_tables(inflate_state *state, inflate_bits *bits, uint32_t literal_count,
                                         uint32_t distance_count) {
    uint8_t lengths[INFLATE_DYNAMIC_LENGTHS_MAX] = {0};
    inflate_lengths_writer writer = {lengths, literal_count + distance_count, 0};
    inflate_rc status = inflate_dynamic_lengths(bits, &state->literal, &writer);
    if (status != INFLATE_OK) {
        return status;
    }
    status = inflate_huffman_build(&state->literal, lengths, literal_count, INFLATE_TREE_LITERAL);
    if (status != INFLATE_OK) {
        return status;
    }
    return inflate_huffman_build(&state->distance, lengths + literal_count, distance_count, INFLATE_TREE_DISTANCE);
}

static inflate_rc inflate_symbol_length(inflate_bits *bits, uint32_t symbol, uint32_t *length) {
    if (symbol < DEFLATE_MATCH_FIRST || symbol > DEFLATE_MATCH_LAST) {
        return INFLATE_BAD_CODE;
    }
    uint32_t code = symbol - DEFLATE_MATCH_FIRST;
    uint32_t extra = 0;
    inflate_rc status = inflate_bits_read(bits, LENGTH_EXTRA_BITS_TABLE[code], &extra);
    if (status != INFLATE_OK) {
        return status;
    }
    *length = LENGTH_BASE_TABLE[code] + extra;
    return INFLATE_OK;
}

static inflate_rc inflate_symbol_distance(inflate_state *state, inflate_bits *bits, uint32_t *distance) {
    uint32_t symbol = 0;
    inflate_rc status = inflate_huffman_decode(&state->distance, bits, &symbol);
    if (status != INFLATE_OK) {
        return status;
    }
    if (symbol >= DEFLATE_DISTANCE_CODES) {
        return INFLATE_BAD_CODE;
    }
    uint32_t extra = 0;
    status = inflate_bits_read(bits, DISTANCE_EXTRA_BITS_TABLE[symbol], &extra);
    if (status != INFLATE_OK) {
        return status;
    }
    *distance = DISTANCE_BASE_TABLE[symbol] + extra;
    return INFLATE_OK;
}

static inflate_rc inflate_symbol_run(inflate_state *state, inflate_bits *bits, const inflate_request *request,
                                     uint32_t symbol) {
    uint32_t length = 0;
    uint32_t distance = 0;
    inflate_rc status = inflate_symbol_length(bits, symbol, &length);
    if (status != INFLATE_OK) {
        return status;
    }
    status = inflate_symbol_distance(state, bits, &distance);
    if (status != INFLATE_OK) {
        return status;
    }
    return inflate_emit_copy(state, request, length, distance);
}

static inflate_rc inflate_code_symbol(inflate_state *state, inflate_bits *bits, const inflate_request *request,
                                      bool *finished) {
    uint32_t symbol = 0;
    inflate_rc status = inflate_huffman_decode(&state->literal, bits, &symbol);
    if (status != INFLATE_OK) {
        return status;
    }
    if (symbol < DEFLATE_END_OF_BLOCK) {
        return inflate_emit_byte(state, request, symbol & UINT8_MAX);
    }
    if (symbol == DEFLATE_END_OF_BLOCK) {
        *finished = true;
        return INFLATE_OK;
    }
    return inflate_symbol_run(state, bits, request, symbol);
}

static inflate_rc inflate_codes_run(inflate_state *state, inflate_bits *bits, const inflate_request *request) {
    bool finished = false;
    while (!finished) {
        inflate_rc status = inflate_code_symbol(state, bits, request, &finished);
        if (status != INFLATE_OK) {
            return status;
        }
    }
    return INFLATE_OK;
}

static inflate_rc inflate_block_dynamic(inflate_state *state, inflate_bits *bits, const inflate_request *request) {
    uint32_t literal_count = 0;
    uint32_t distance_count = 0;
    uint32_t code_count = 0;
    inflate_rc status = inflate_dynamic_counts(bits, &literal_count, &distance_count, &code_count);
    if (status != INFLATE_OK) {
        return status;
    }
    status = inflate_dynamic_code_table(state, bits, code_count);
    if (status != INFLATE_OK) {
        return status;
    }
    status = inflate_dynamic_tables(state, bits, literal_count, distance_count);
    if (status != INFLATE_OK) {
        return status;
    }
    return inflate_codes_run(state, bits, request);
}

static inflate_rc inflate_block_run(inflate_state *state, inflate_bits *bits, const inflate_request *request,
                                    uint32_t header) {
    uint32_t type = (header >> 1) & DEFLATE_TYPE_MASK;
    if (type == DEFLATE_TYPE_STORED) {
        return inflate_block_stored(state, bits, request);
    }
    if (type == DEFLATE_TYPE_FIXED) {
        return inflate_block_fixed(state, bits, request);
    }
    if (type == DEFLATE_TYPE_DYNAMIC) {
        return inflate_block_dynamic(state, bits, request);
    }
    return INFLATE_BAD_BLOCK;
}

inflate_rc inflate_blocks_run(inflate_state *state, inflate_bits *bits, const inflate_request *request) {
    uint32_t header = 0;
    for (;;) {
        inflate_rc status = inflate_bits_read(bits, DEFLATE_HEADER_BITS, &header);
        if (status != INFLATE_OK) {
            return status;
        }
        status = inflate_block_run(state, bits, request, header);
        if (status != INFLATE_OK) {
            return status;
        }
        if ((header & 1u) != 0) {
            return INFLATE_OK;
        }
    }
}
