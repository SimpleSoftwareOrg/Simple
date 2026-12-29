#ifndef LIB_FMT_INFLATE_SRC_INFLATE_INTERNAL_H
#define LIB_FMT_INFLATE_SRC_INFLATE_INTERNAL_H

#include "lib/fmt/inflate/inflate.h"

enum {
    INFLATE_DYNAMIC_LENGTHS_MAX = 318,
    INFLATE_CODE_LENGTH_SYMBOLS = 19,
    INFLATE_STORED_BLOCK_MAX = 65535,
    INFLATE_ADLER_MODULUS = 65521
};

typedef struct inflate_bits {
    const uint8_t *input;
    size_t length;
    size_t position;
    uint32_t held;
    uint32_t held_bits;
} inflate_bits;

typedef enum {
    INFLATE_TREE_CODE_LENGTH = 0,
    INFLATE_TREE_LITERAL = 1,
    INFLATE_TREE_DISTANCE = 2
} inflate_tree_kind;

typedef struct inflate_lengths_writer {
    uint8_t *lengths;
    uint32_t total;
    uint32_t index;
} inflate_lengths_writer;

void inflate_bits_init(inflate_bits *bits, const uint8_t *input, size_t length);
__attribute__((warn_unused_result)) inflate_rc inflate_bits_read(inflate_bits *bits, uint32_t count, uint32_t *value);
void inflate_bits_align(inflate_bits *bits);

__attribute__((warn_unused_result)) inflate_rc inflate_huffman_build(inflate_huffman *table, const uint8_t *lengths, uint32_t symbol_count,
                                                                     inflate_tree_kind kind);
__attribute__((warn_unused_result)) inflate_rc inflate_huffman_decode(const inflate_huffman *table, inflate_bits *bits, uint32_t *symbol);

__attribute__((warn_unused_result)) inflate_rc inflate_emit_byte(inflate_state *state, const inflate_request *request, uint8_t byte);
__attribute__((warn_unused_result)) inflate_rc inflate_emit_copy(inflate_state *state, const inflate_request *request, uint32_t length,
                                                                 uint32_t distance);
__attribute__((warn_unused_result)) inflate_rc inflate_flush(inflate_state *state, const inflate_request *request);

__attribute__((warn_unused_result)) inflate_rc inflate_blocks_run(inflate_state *state, inflate_bits *bits, const inflate_request *request);

#endif
