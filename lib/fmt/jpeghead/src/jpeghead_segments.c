#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/fmt/jpeghead/src/jpeghead_internal.h"

static const uint8_t JPEGHEAD_JFIF_SIG[5] = {'J', 'F', 'I', 'F', 0x00};

enum {
    JPEGHEAD_APP0_THUMB_WIDTH_AT = 12,
    JPEGHEAD_APP0_THUMB_HEIGHT_AT = 13,
    JPEGHEAD_SOF_HEIGHT_AT = 1,
    JPEGHEAD_SOF_WIDTH_AT = 3,
    JPEGHEAD_SOF_COMPONENTS_AT = 5,
    JPEGHEAD_SAMPLING_MAX = 2,
    JPEGHEAD_SOS_COMPONENT_BYTES = 2
};

jpeghead_rc_t jpeghead_take_segment(jpeghead_state_t *state, jpeghead_segment_t *segment) {
    if (state->length - state->position < JPEGHEAD_SEGMENT_LEN_MIN) {
        return JPEGHEAD_TRUNCATED;
    }
    uint32_t total = core_load_be16(state->bytes + state->position);
    if (total < JPEGHEAD_SEGMENT_LEN_MIN) {
        return JPEGHEAD_BAD_SEGMENT_LENGTH;
    }
    size_t payload = total - JPEGHEAD_SEGMENT_LEN_MIN;
    size_t payload_start = state->position + JPEGHEAD_SEGMENT_LEN_MIN;
    if (payload > state->length - payload_start) {
        return JPEGHEAD_TRUNCATED;
    }
    segment->data = state->bytes + payload_start;
    segment->length = payload;
    state->position = payload_start + payload;
    return JPEGHEAD_OK;
}

static jpeghead_rc_t jpeghead_check_app0_body(const jpeghead_segment_t *segment) {
    if (segment->length < JPEGHEAD_APP0_PAYLOAD) {
        return JPEGHEAD_BAD_APP0;
    }
    if (segment->length > JPEGHEAD_APP0_PAYLOAD) {
        return JPEGHEAD_BAD_APP0;
    }
    if (memcmp(segment->data, JPEGHEAD_JFIF_SIG, sizeof JPEGHEAD_JFIF_SIG) != 0) {
        return JPEGHEAD_BAD_APP0;
    }
    if (segment->data[JPEGHEAD_APP0_THUMB_WIDTH_AT] != 0u || segment->data[JPEGHEAD_APP0_THUMB_HEIGHT_AT] != 0u) {
        return JPEGHEAD_BAD_APP0;
    }
    return JPEGHEAD_OK;
}

jpeghead_rc_t jpeghead_check_app0(jpeghead_state_t *state, const jpeghead_segment_t *segment) {
    if (state->have_app0) {
        return JPEGHEAD_DUPLICATE_APP0;
    }
    if (state->seen_segment) {
        return JPEGHEAD_APP0_ORDER;
    }
    jpeghead_rc_t status = jpeghead_check_app0_body(segment);
    if (status != JPEGHEAD_OK) {
        return status;
    }
    state->have_app0 = true;
    return JPEGHEAD_OK;
}

jpeghead_rc_t jpeghead_check_dri(jpeghead_state_t *state, const jpeghead_segment_t *segment) {
    if (segment->length != JPEGHEAD_DRI_PAYLOAD) {
        return JPEGHEAD_BAD_DRI;
    }
    uint32_t interval = core_load_be16(segment->data);
    state->dri_enabled = interval != 0u;
    return JPEGHEAD_OK;
}

static jpeghead_rc_t jpeghead_check_sof_size(const uint8_t *data, jpeghead_state_t *state) {
    uint32_t height = core_load_be16(data + JPEGHEAD_SOF_HEIGHT_AT);
    uint32_t width = core_load_be16(data + JPEGHEAD_SOF_WIDTH_AT);
    if (height == 0u || height > JPEGHEAD_HEIGHT_MAX) {
        return JPEGHEAD_BAD_HEIGHT;
    }
    if (width == 0u || width > JPEGHEAD_WIDTH_MAX) {
        return JPEGHEAD_BAD_WIDTH;
    }
    state->width = width;
    state->height = height;
    return JPEGHEAD_OK;
}

static jpeghead_rc_t jpeghead_check_sof_component(const uint8_t *entry, uint32_t expected_ident) {
    uint32_t ident = entry[0];
    uint32_t factor = entry[1];
    uint32_t horz = (factor >> JPEGHEAD_HALF_BITS) & JPEGHEAD_HALF_MASK;
    uint32_t vert = factor & JPEGHEAD_HALF_MASK;
    if (ident != expected_ident) {
        return JPEGHEAD_BAD_COMPONENTS;
    }
    if (horz < 1u || horz > JPEGHEAD_SAMPLING_MAX || vert < 1u || vert > JPEGHEAD_SAMPLING_MAX) {
        return JPEGHEAD_BAD_SAMPLING;
    }
    return JPEGHEAD_OK;
}

static jpeghead_rc_t jpeghead_check_sof_header(const jpeghead_segment_t *segment,
                                               jpeghead_state_t *state) {
    if (segment->length < JPEGHEAD_SOF_HEADER_MIN) {
        return JPEGHEAD_BAD_FRAME;
    }
    if (segment->data[0] != JPEGHEAD_PRECISION_BITS) {
        return JPEGHEAD_BAD_PRECISION;
    }
    jpeghead_rc_t status = jpeghead_check_sof_size(segment->data, state);
    if (status != JPEGHEAD_OK) {
        return status;
    }
    if (segment->data[JPEGHEAD_SOF_COMPONENTS_AT] != JPEGHEAD_COMPONENTS) {
        return JPEGHEAD_BAD_COMPONENTS;
    }
    if (segment->length != JPEGHEAD_SOF_PAYLOAD) {
        return JPEGHEAD_BAD_FRAME;
    }
    return JPEGHEAD_OK;
}

jpeghead_rc_t jpeghead_check_sof(jpeghead_state_t *state, const jpeghead_segment_t *segment,
                                 bool progressive) {
    if (state->have_frame) {
        return JPEGHEAD_DUPLICATE_FRAME;
    }
    jpeghead_rc_t status = jpeghead_check_sof_header(segment, state);
    if (status != JPEGHEAD_OK) {
        return status;
    }
    for (uint32_t index = 0; index < JPEGHEAD_COMPONENTS; index++) {
        size_t offset = JPEGHEAD_SOF_HEADER_MIN + ((size_t)index * JPEGHEAD_COMPONENTS);
        status = jpeghead_check_sof_component(segment->data + offset, index + 1u);
        if (status != JPEGHEAD_OK) {
            return status;
        }
    }
    state->progressive = progressive;
    state->have_frame = true;
    return JPEGHEAD_OK;
}

static jpeghead_rc_t jpeghead_check_sos_components(const uint8_t *data, uint32_t count,
                                                   bool progressive) {
    uint32_t seen_mask = 0u;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t ident = data[1u + (index * JPEGHEAD_SOS_COMPONENT_BYTES)];
        if (ident < 1u || ident > JPEGHEAD_COMPONENTS) {
            return JPEGHEAD_BAD_SCAN;
        }
        uint32_t bit = 1u << (ident - 1u);
        if ((seen_mask & bit) != 0u) {
            return JPEGHEAD_BAD_SCAN;
        }
        seen_mask |= bit;
    }
    if (!progressive && seen_mask != JPEGHEAD_ALL_COMPONENTS_MASK) {
        return JPEGHEAD_BAD_SCAN;
    }
    return JPEGHEAD_OK;
}

static jpeghead_rc_t jpeghead_check_sos_ready(const jpeghead_state_t *state) {
    if (!state->have_frame) {
        return JPEGHEAD_MISSING_FRAME;
    }
    if (!state->have_dqt) {
        return JPEGHEAD_MISSING_TABLES;
    }
    if (!state->have_dht) {
        return JPEGHEAD_MISSING_TABLES;
    }
    if (!state->progressive && state->scans >= 1u) {
        return JPEGHEAD_TOO_MANY_SCANS;
    }
    if (state->progressive && state->scans >= JPEGHEAD_SCANS_MAX) {
        return JPEGHEAD_TOO_MANY_SCANS;
    }
    return JPEGHEAD_OK;
}

static jpeghead_rc_t jpeghead_check_sos_header(const jpeghead_state_t *state,
                                               const jpeghead_segment_t *segment) {
    if (segment->length < 1u) {
        return JPEGHEAD_BAD_SCAN;
    }
    uint32_t count = segment->data[0];
    if (count < 1u) {
        return JPEGHEAD_BAD_SCAN;
    }
    if (count > JPEGHEAD_COMPONENTS) {
        return JPEGHEAD_BAD_SCAN;
    }
    size_t expected = 1u + ((size_t)count * JPEGHEAD_SOS_COMPONENT_BYTES) + JPEGHEAD_SOS_TRAILER;
    if (segment->length != expected) {
        return JPEGHEAD_BAD_SCAN;
    }
    return jpeghead_check_sos_components(segment->data, count, state->progressive);
}

static jpeghead_rc_t jpeghead_skip_scan_escape(jpeghead_state_t *state, bool *ended) {
    if (state->length - state->position < JPEGHEAD_MARKER_BYTES) {
        return JPEGHEAD_TRUNCATED;
    }
    uint32_t next = state->bytes[state->position + 1u];
    if (next == JPEGHEAD_MARKER_STUFF) {
        state->position += JPEGHEAD_MARKER_BYTES;
        return JPEGHEAD_OK;
    }
    if (next >= JPEGHEAD_MARKER_RST0 && next <= JPEGHEAD_MARKER_RST7) {
        if (!state->dri_enabled) {
            return JPEGHEAD_BAD_RESTART;
        }
        state->position += JPEGHEAD_MARKER_BYTES;
        return JPEGHEAD_OK;
    }
    *ended = true;
    return JPEGHEAD_OK;
}

static jpeghead_rc_t jpeghead_scan_finish(const jpeghead_state_t *state, size_t scan_start) {
    if (state->position == scan_start) {
        return JPEGHEAD_EMPTY_SCAN;
    }
    return JPEGHEAD_OK;
}

static jpeghead_rc_t jpeghead_scan_entropy(jpeghead_state_t *state) {
    size_t scan_start = state->position;
    bool ended = false;
    while (state->position < state->length) {
        if (state->bytes[state->position] != JPEGHEAD_MARKER_PREFIX) {
            state->position++;
            continue;
        }
        jpeghead_rc_t status = jpeghead_skip_scan_escape(state, &ended);
        if (status != JPEGHEAD_OK) {
            return status;
        }
        if (ended) {
            return jpeghead_scan_finish(state, scan_start);
        }
    }
    return JPEGHEAD_MISSING_EOI;
}

jpeghead_rc_t jpeghead_handle_sos(jpeghead_state_t *state) {
    state->seen_segment = true;
    jpeghead_rc_t status = jpeghead_check_sos_ready(state);
    if (status != JPEGHEAD_OK) {
        return status;
    }
    jpeghead_segment_t segment;
    status = jpeghead_take_segment(state, &segment);
    if (status != JPEGHEAD_OK) {
        return status;
    }
    status = jpeghead_check_sos_header(state, &segment);
    if (status != JPEGHEAD_OK) {
        return status;
    }
    state->scans++;
    return jpeghead_scan_entropy(state);
}
