#include "lib/fmt/inflate/src/inflate_internal.h"

static void output_append(inflate_state *state, uint8_t byte) {
    state->window[state->window_position] = byte;
    state->window_position = (state->window_position + 1u) & (INFLATE_WINDOW_BYTES - 1u);
    if (state->window_filled < INFLATE_WINDOW_BYTES) {
        state->window_filled++;
    }
    state->pending_length++;
    state->adler_a += byte;
    if (state->adler_a >= INFLATE_ADLER_MODULUS) {
        state->adler_a -= INFLATE_ADLER_MODULUS;
    }
    state->adler_b += state->adler_a;
    if (state->adler_b >= INFLATE_ADLER_MODULUS) {
        state->adler_b -= INFLATE_ADLER_MODULUS;
    }
    state->output_length++;
}

inflate_rc inflate_flush(inflate_state *state, const inflate_request *request) {
    if (state->pending_length == 0) {
        return INFLATE_OK;
    }
    uint32_t start = (state->window_position + INFLATE_WINDOW_BYTES - state->pending_length) &
                     (INFLATE_WINDOW_BYTES - 1u);
    uint32_t first = INFLATE_WINDOW_BYTES - start;
    if (first >= state->pending_length) {
        first = state->pending_length;
    }
    if (!request->sink(request->context, state->window + start, first)) {
        return INFLATE_SINK_REFUSED;
    }
    uint32_t second = state->pending_length - first;
    if (second > 0 && !request->sink(request->context, state->window, second)) {
        return INFLATE_SINK_REFUSED;
    }
    state->pending_length = 0;
    return INFLATE_OK;
}

inflate_rc inflate_emit_byte(inflate_state *state, const inflate_request *request, uint8_t byte) {
    if (state->output_length >= request->output_limit) {
        return INFLATE_TOO_LONG;
    }
    if (state->pending_length == INFLATE_WINDOW_BYTES) {
        inflate_rc status = inflate_flush(state, request);
        if (status != INFLATE_OK) {
            return status;
        }
    }
    output_append(state, byte);
    return INFLATE_OK;
}

inflate_rc inflate_emit_copy(inflate_state *state, const inflate_request *request, uint32_t length,
                             uint32_t distance) {
    if (distance == 0 || distance > state->window_filled) {
        return INFLATE_BAD_DISTANCE;
    }
    if (state->output_length > request->output_limit ||
        length > request->output_limit - state->output_length) {
        return INFLATE_TOO_LONG;
    }
    for (uint32_t index = 0; index < length; index++) {
        uint32_t source = (state->window_position + INFLATE_WINDOW_BYTES - distance) &
                          (INFLATE_WINDOW_BYTES - 1u);
        uint8_t byte = state->window[source];
        inflate_rc status = inflate_emit_byte(state, request, byte);
        if (status != INFLATE_OK) {
            return status;
        }
    }
    return INFLATE_OK;
}
