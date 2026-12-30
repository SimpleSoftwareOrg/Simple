#include "lib/base/core/bytes.h"
#include "lib/fmt/inflate/src/inflate_internal.h"

/* The two bytes before the blocks (RFC 1950): method and window size, then a check, the dictionary flag and the level. */
enum {
    ZLIB_METHOD_MASK = 0x0F,
    ZLIB_METHOD_DEFLATE = 8,
    ZLIB_WINDOW_SHIFT = 4,
    ZLIB_WINDOW_MAX = 7,
    ZLIB_CHECK_DIVISOR = 31,
    ZLIB_FLAG_DICTIONARY = 0x20,
    ZLIB_ADLER_BYTES = 4
};

static bool request_valid(const inflate_state *state, const inflate_request *request) {
    if (state == NULL || request == NULL || request->sink == NULL) {
        return false;
    }
    if (request->input == NULL && request->input_length > 0) {
        return false;
    }
    return request->output_limit <= INFLATE_OUTPUT_MAX;
}

static void state_reset(inflate_state *state) {
    state->window_position = 0;
    state->window_filled = 0;
    state->pending_length = 0;
    state->adler_a = 1;
    state->adler_b = 0;
    state->output_length = 0;
}

static bool inflate_header_valid(uint32_t cmf, uint32_t flg) {
    if ((cmf & ZLIB_METHOD_MASK) != ZLIB_METHOD_DEFLATE) {
        return false;
    }
    if ((cmf >> ZLIB_WINDOW_SHIFT) > ZLIB_WINDOW_MAX) {
        return false;
    }
    if (((cmf << CORE_BITS_OF_BYTE) | flg) % ZLIB_CHECK_DIVISOR != 0) {
        return false;
    }
    return (flg & ZLIB_FLAG_DICTIONARY) == 0;
}

static inflate_rc inflate_check_header(inflate_bits *bits) {
    uint32_t cmf = 0;
    uint32_t flg = 0;
    inflate_rc status = inflate_bits_read(bits, CORE_BITS_OF_BYTE, &cmf);
    if (status != INFLATE_OK) {
        return status;
    }
    status = inflate_bits_read(bits, CORE_BITS_OF_BYTE, &flg);
    if (status != INFLATE_OK) {
        return status;
    }
    return inflate_header_valid(cmf, flg) ? INFLATE_OK : INFLATE_BAD_HEADER;
}

static inflate_rc inflate_check_trailer(inflate_state *state, inflate_bits *bits) {
    inflate_bits_align(bits);
    uint32_t expected = 0;
    for (uint32_t index = 0; index < ZLIB_ADLER_BYTES; index++) {
        uint32_t byte_value = 0;
        inflate_rc status = inflate_bits_read(bits, CORE_BITS_OF_BYTE, &byte_value);
        if (status != INFLATE_OK) {
            return status;
        }
        expected = (expected << CORE_BITS_OF_BYTE) | byte_value;
    }
    uint32_t actual = (state->adler_b << CORE_BITS_OF_16) | state->adler_a;
    if (expected != actual) {
        return INFLATE_BAD_CHECK;
    }
    if (bits->held_bits != 0 || bits->position != bits->length) {
        return INFLATE_TRAILING;
    }
    return INFLATE_OK;
}

static inflate_rc inflate_run_stream(inflate_state *state, inflate_bits *bits, const inflate_request *request) {
    inflate_rc status = inflate_check_header(bits);
    if (status != INFLATE_OK) {
        return status;
    }
    status = inflate_blocks_run(state, bits, request);
    if (status != INFLATE_OK) {
        return status;
    }
    status = inflate_check_trailer(state, bits);
    if (status != INFLATE_OK) {
        return status;
    }
    return inflate_flush(state, request);
}

inflate_rc inflate_stream(inflate_state *state, const inflate_request *request) {
    if (!request_valid(state, request)) {
        return INFLATE_ARG;
    }
    state_reset(state);
    inflate_bits bits;
    inflate_bits_init(&bits, request->input, request->input_length);
    return inflate_run_stream(state, &bits, request);
}
