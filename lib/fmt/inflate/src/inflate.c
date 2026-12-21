#include "lib/fmt/inflate/src/inflate_internal.h"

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
    if ((cmf & 0x0Fu) != 8u) {
        return false;
    }
    if ((cmf >> 4) > 7u) {
        return false;
    }
    if (((cmf << 8) | flg) % 31u != 0) {
        return false;
    }
    return (flg & 0x20u) == 0;
}

static inflate_rc inflate_check_header(inflate_bits *bits) {
    uint32_t cmf = 0;
    uint32_t flg = 0;
    inflate_rc status = inflate_bits_read(bits, 8, &cmf);
    if (status != INFLATE_OK) {
        return status;
    }
    status = inflate_bits_read(bits, 8, &flg);
    if (status != INFLATE_OK) {
        return status;
    }
    return inflate_header_valid(cmf, flg) ? INFLATE_OK : INFLATE_BAD_HEADER;
}

static inflate_rc inflate_check_trailer(inflate_state *state, inflate_bits *bits) {
    inflate_bits_align(bits);
    uint32_t expected = 0;
    for (uint32_t index = 0; index < 4u; index++) {
        uint32_t byte_value = 0;
        inflate_rc status = inflate_bits_read(bits, 8, &byte_value);
        if (status != INFLATE_OK) {
            return status;
        }
        expected = (expected << 8) | byte_value;
    }
    uint32_t actual = (state->adler_b << 16) | state->adler_a;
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
