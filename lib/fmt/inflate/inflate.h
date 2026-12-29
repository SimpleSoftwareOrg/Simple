#ifndef LIB_FMT_INFLATE_INFLATE_H
#define LIB_FMT_INFLATE_INFLATE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    INFLATE_WINDOW_BYTES = 32768,
    INFLATE_OUTPUT_MAX = 67108864,
    INFLATE_MAX_CODE_BITS = 15,
    INFLATE_LITERAL_SYMBOLS_MAX = 288,
    INFLATE_DISTANCE_SYMBOLS_MAX = 32
};

typedef enum {
    INFLATE_OK = 0,
    INFLATE_TRUNCATED = 1,
    INFLATE_BAD_HEADER = 2,
    INFLATE_BAD_BLOCK = 3,
    INFLATE_BAD_CODE = 4,
    INFLATE_BAD_DISTANCE = 5,
    INFLATE_BAD_CHECK = 6,
    INFLATE_TOO_LONG = 7,
    INFLATE_SINK_REFUSED = 8,
    INFLATE_TRAILING = 9,
    INFLATE_ARG = 10
} inflate_rc;

typedef bool (*inflate_sink_fn)(void *context, const uint8_t *bytes, size_t length);

typedef struct inflate_huffman {
    uint16_t counts[16];
    uint16_t symbols[INFLATE_LITERAL_SYMBOLS_MAX];
} inflate_huffman;

typedef struct inflate_state {
    uint8_t window[INFLATE_WINDOW_BYTES];
    inflate_huffman literal;
    inflate_huffman distance;
    uint32_t window_position;
    uint32_t window_filled;
    uint32_t pending_length;
    uint32_t adler_a;
    uint32_t adler_b;
    uint64_t output_length;
} inflate_state;

typedef struct inflate_request {
    const uint8_t *input;
    size_t input_length;
    uint64_t output_limit;
    inflate_sink_fn sink;
    void *context;
} inflate_request;

__attribute__((warn_unused_result)) inflate_rc inflate_stream(inflate_state *state, const inflate_request *request);

#endif
