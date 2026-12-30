#include <string.h>

#include "lib/fmt/jpeghead/src/jpeghead_internal.h"

static void jpeghead_zero_info(jpeghead_info_t *info) {
    info->width = 0u;
    info->height = 0u;
    info->progressive = false;
}

static void jpeghead_state_init(jpeghead_state_t *state, const uint8_t *bytes, size_t length) {
    memset(state, 0, sizeof *state);
    state->bytes = bytes;
    state->length = length;
}

static jpeghead_rc_t jpeghead_check_soi(jpeghead_state_t *state) {
    if (state->length < JPEGHEAD_MARKER_BYTES) {
        return JPEGHEAD_TRUNCATED;
    }
    if (state->bytes[0] != JPEGHEAD_MARKER_PREFIX) {
        return JPEGHEAD_BAD_SOI;
    }
    if (state->bytes[1] != JPEGHEAD_MARKER_SOI) {
        return JPEGHEAD_BAD_SOI;
    }
    state->position = JPEGHEAD_MARKER_BYTES;
    return JPEGHEAD_OK;
}

static jpeghead_rc_t jpeghead_skip_fill(jpeghead_state_t *state) {
    uint32_t fill_count = 0u;
    while (state->position < state->length &&
           state->bytes[state->position] == JPEGHEAD_MARKER_PREFIX) {
        fill_count++;
        if (fill_count > JPEGHEAD_FILL_MAX) {
            return JPEGHEAD_TOO_MANY_FILL;
        }
        state->position++;
    }
    return JPEGHEAD_OK;
}

static jpeghead_rc_t jpeghead_next_marker(jpeghead_state_t *state, uint32_t *marker) {
    if (state->position >= state->length) {
        return JPEGHEAD_MISSING_EOI;
    }
    if (state->bytes[state->position] != JPEGHEAD_MARKER_PREFIX) {
        return JPEGHEAD_BAD_MARKER;
    }
    state->position++;
    jpeghead_rc_t status = jpeghead_skip_fill(state);
    if (status != JPEGHEAD_OK) {
        return status;
    }
    if (state->position >= state->length) {
        return JPEGHEAD_TRUNCATED;
    }
    *marker = state->bytes[state->position];
    state->position++;
    return JPEGHEAD_OK;
}

static jpeghead_rc_t jpeghead_handle_eoi(jpeghead_state_t *state) {
    if (state->position != state->length) {
        return JPEGHEAD_TRAILING_DATA;
    }
    if (!state->have_app0) {
        return JPEGHEAD_MISSING_APP0;
    }
    if (!state->have_frame) {
        return JPEGHEAD_MISSING_FRAME;
    }
    if (!state->have_dqt || !state->have_dht) {
        return JPEGHEAD_MISSING_TABLES;
    }
    if (state->scans == 0u) {
        return JPEGHEAD_MISSING_SCAN;
    }
    state->done = true;
    return JPEGHEAD_OK;
}

static jpeghead_rc_t jpeghead_handle_table(jpeghead_state_t *state, uint32_t marker) {
    jpeghead_segment_t segment;
    jpeghead_rc_t status = jpeghead_take_segment(state, &segment);
    if (status != JPEGHEAD_OK) {
        return status;
    }
    state->seen_segment = true;
    if (marker == JPEGHEAD_MARKER_DQT) {
        return jpeghead_check_dqt(state, &segment);
    }
    return jpeghead_check_dht(state, &segment);
}

static jpeghead_rc_t jpeghead_handle_meta(jpeghead_state_t *state, uint32_t marker) {
    jpeghead_segment_t segment;
    jpeghead_rc_t status = jpeghead_take_segment(state, &segment);
    if (status != JPEGHEAD_OK) {
        return status;
    }
    if (marker == JPEGHEAD_MARKER_APP0) {
        return jpeghead_check_app0(state, &segment);
    }
    state->seen_segment = true;
    return jpeghead_check_dri(state, &segment);
}

static jpeghead_rc_t jpeghead_handle_frame(jpeghead_state_t *state, uint32_t marker) {
    jpeghead_segment_t segment;
    jpeghead_rc_t status = jpeghead_take_segment(state, &segment);
    if (status != JPEGHEAD_OK) {
        return status;
    }
    state->seen_segment = true;
    return jpeghead_check_sof(state, &segment, marker == JPEGHEAD_MARKER_SOF2);
}

static jpeghead_rc_t jpeghead_reject_marker(uint32_t marker) {
    if ((marker >= JPEGHEAD_MARKER_APP1 && marker <= JPEGHEAD_MARKER_APP15) ||
        marker == JPEGHEAD_MARKER_COM) {
        return JPEGHEAD_PRIVATE_DATA;
    }
    if (marker >= JPEGHEAD_MARKER_RST0 && marker <= JPEGHEAD_MARKER_RST7) {
        return JPEGHEAD_BAD_RESTART;
    }
    return JPEGHEAD_BAD_MARKER;
}

static jpeghead_rc_t jpeghead_dispatch_marker(jpeghead_state_t *state, uint32_t marker) {
    if (marker == JPEGHEAD_MARKER_EOI) {
        return jpeghead_handle_eoi(state);
    }
    if (marker == JPEGHEAD_MARKER_SOS) {
        return jpeghead_handle_sos(state);
    }
    if (marker == JPEGHEAD_MARKER_DQT || marker == JPEGHEAD_MARKER_DHT) {
        return jpeghead_handle_table(state, marker);
    }
    if (marker == JPEGHEAD_MARKER_APP0 || marker == JPEGHEAD_MARKER_DRI) {
        return jpeghead_handle_meta(state, marker);
    }
    if (marker == JPEGHEAD_MARKER_SOF0 || marker == JPEGHEAD_MARKER_SOF2) {
        return jpeghead_handle_frame(state, marker);
    }
    return jpeghead_reject_marker(marker);
}

static jpeghead_rc_t jpeghead_parse_all(jpeghead_state_t *state) {
    jpeghead_rc_t status = jpeghead_check_soi(state);
    if (status != JPEGHEAD_OK) {
        return status;
    }
    while (!state->done) {
        uint32_t marker = 0u;
        status = jpeghead_next_marker(state, &marker);
        if (status != JPEGHEAD_OK) {
            return status;
        }
        status = jpeghead_dispatch_marker(state, marker);
        if (status != JPEGHEAD_OK) {
            return status;
        }
    }
    return JPEGHEAD_OK;
}

static jpeghead_rc_t jpeghead_run_checked(const uint8_t *bytes, size_t length,
                                          jpeghead_info_t *info) {
    if (length < JPEGHEAD_BYTES_MIN || length > JPEGHEAD_BYTES_MAX) {
        return JPEGHEAD_BAD_LENGTH;
    }
    jpeghead_state_t state;
    jpeghead_state_init(&state, bytes, length);
    jpeghead_rc_t status = jpeghead_parse_all(&state);
    if (status != JPEGHEAD_OK) {
        return status;
    }
    info->width = state.width;
    info->height = state.height;
    info->progressive = state.progressive;
    return JPEGHEAD_OK;
}

jpeghead_rc_t jpeghead_read(const uint8_t *bytes, size_t length, jpeghead_info_t *info) {
    if (info == NULL) {
        return JPEGHEAD_ARG;
    }
    jpeghead_zero_info(info);
    if (bytes == NULL) {
        return JPEGHEAD_ARG;
    }
    return jpeghead_run_checked(bytes, length, info);
}
