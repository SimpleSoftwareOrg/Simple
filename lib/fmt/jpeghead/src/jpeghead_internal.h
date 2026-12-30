#ifndef LIB_FMT_JPEGHEAD_SRC_JPEGHEAD_INTERNAL_H
#define LIB_FMT_JPEGHEAD_SRC_JPEGHEAD_INTERNAL_H

#include "lib/fmt/jpeghead/jpeghead.h"

enum {
    JPEGHEAD_MARKER_PREFIX = 0xFF,
    JPEGHEAD_MARKER_STUFF = 0x00,
    JPEGHEAD_MARKER_SOF0 = 0xC0,
    JPEGHEAD_MARKER_SOF2 = 0xC2,
    JPEGHEAD_MARKER_DHT = 0xC4,
    JPEGHEAD_MARKER_RST0 = 0xD0,
    JPEGHEAD_MARKER_RST7 = 0xD7,
    JPEGHEAD_MARKER_SOI = 0xD8,
    JPEGHEAD_MARKER_EOI = 0xD9,
    JPEGHEAD_MARKER_SOS = 0xDA,
    JPEGHEAD_MARKER_DQT = 0xDB,
    JPEGHEAD_MARKER_DRI = 0xDD,
    JPEGHEAD_MARKER_APP0 = 0xE0,
    JPEGHEAD_MARKER_APP1 = 0xE1,
    JPEGHEAD_MARKER_APP15 = 0xEF,
    JPEGHEAD_MARKER_COM = 0xFE,
    JPEGHEAD_SOF_HEADER_MIN = 6,
    JPEGHEAD_SOS_TRAILER = 3,
    JPEGHEAD_MARKER_BYTES = 2,
    JPEGHEAD_HALF_BITS = 4,
    JPEGHEAD_HALF_MASK = 0x0F,
    JPEGHEAD_ALL_COMPONENTS_MASK = 7
};

typedef struct jpeghead_state_t {
    const uint8_t *bytes;
    size_t length;
    size_t position;
    uint32_t width;
    uint32_t height;
    uint32_t scans;
    uint32_t dqt_mask;
    bool progressive;
    bool have_app0;
    bool seen_segment;
    bool have_frame;
    bool have_dqt;
    bool have_dht;
    bool dri_enabled;
    bool done;
} jpeghead_state_t;

typedef struct jpeghead_segment_t {
    const uint8_t *data;
    size_t length;
} jpeghead_segment_t;

__attribute__((warn_unused_result)) jpeghead_rc_t jpeghead_take_segment(jpeghead_state_t *state, jpeghead_segment_t *segment);
__attribute__((warn_unused_result)) jpeghead_rc_t jpeghead_check_app0(jpeghead_state_t *state, const jpeghead_segment_t *segment);
__attribute__((warn_unused_result)) jpeghead_rc_t jpeghead_check_dri(jpeghead_state_t *state, const jpeghead_segment_t *segment);
__attribute__((warn_unused_result)) jpeghead_rc_t jpeghead_check_sof(jpeghead_state_t *state, const jpeghead_segment_t *segment,
                                                                     bool progressive);
__attribute__((warn_unused_result)) jpeghead_rc_t jpeghead_check_dqt(jpeghead_state_t *state, const jpeghead_segment_t *segment);
__attribute__((warn_unused_result)) jpeghead_rc_t jpeghead_check_dht(jpeghead_state_t *state, const jpeghead_segment_t *segment);
__attribute__((warn_unused_result)) jpeghead_rc_t jpeghead_handle_sos(jpeghead_state_t *state);

#endif
