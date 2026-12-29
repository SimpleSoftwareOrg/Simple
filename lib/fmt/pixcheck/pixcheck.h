#ifndef LIB_FMT_PIXCHECK_PIXCHECK_H
#define LIB_FMT_PIXCHECK_PIXCHECK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    PIXCHECK_FRAME_MAX = 4096,
    PIXCHECK_DIGEST_BYTES = 32,
    PIXCHECK_RGB_CHANNELS = 3,
    PIXCHECK_DELTA_MAX = 255,
    PIXCHECK_TOL_MAX = 100,
    PIXCHECK_HASH_STATE_BYTES = 128
};

typedef enum pixcheck_kind {
    PIXCHECK_KIND_HASH = 0,
    PIXCHECK_KIND_CROP = 1,
    PIXCHECK_KIND_COUNT = 2
} pixcheck_kind;

typedef enum pixcheck_code {
    PIXCHECK_OK = 0,
    PIXCHECK_REFUSED_NULL = 1,
    PIXCHECK_REFUSED_FRAME = 2,
    PIXCHECK_REFUSED_RECT = 3,
    PIXCHECK_REFUSED_REFERENCE = 4,
    PIXCHECK_REFUSED_TOLERANCE = 5,
    PIXCHECK_REFUSED_ROW_ORDER = 6,
    PIXCHECK_REFUSED_ROW_EARLY = 7,
    PIXCHECK_REFUSED_KIND = 8,
    PIXCHECK_REFUSED_HASH = 9
} pixcheck_code;

typedef struct pixcheck_rect {
    uint32_t left;
    uint32_t top;
    uint32_t width;
    uint32_t height;
} pixcheck_rect;

typedef struct pixcheck_request {
    uint32_t frame_width;
    uint32_t frame_height;
    pixcheck_rect rect;
    pixcheck_kind kind;
    const uint8_t *reference;
    size_t reference_len;
    uint8_t delta;
    uint8_t tol_pct;
} pixcheck_request;

typedef struct pixcheck_row {
    uint32_t index;
    const uint8_t *bytes;
} pixcheck_row;

typedef struct pixcheck_result {
    uint8_t digest[PIXCHECK_DIGEST_BYTES];
    uint64_t differing;
    bool match;
} pixcheck_result;

typedef struct pixcheck_run {
    _Alignas(8) uint8_t hash_state[PIXCHECK_HASH_STATE_BYTES];
    const uint8_t *reference;
    uint64_t differing;
    uint32_t frame_width;
    uint32_t frame_height;
    uint32_t rect_left;
    uint32_t rect_top;
    uint32_t rect_width;
    uint32_t rect_height;
    uint32_t next_row;
    uint32_t last_row;
    pixcheck_code refused;
    pixcheck_kind kind;
    uint8_t delta;
    uint8_t tol_pct;
    bool done;
    bool match;
    uint8_t digest[PIXCHECK_DIGEST_BYTES];
} pixcheck_run;

__attribute__((warn_unused_result)) pixcheck_code pixcheck_begin(pixcheck_run *run, const pixcheck_request *request);
__attribute__((warn_unused_result)) pixcheck_code pixcheck_feed(pixcheck_run *run, const pixcheck_row *row);
__attribute__((warn_unused_result)) pixcheck_code pixcheck_end(pixcheck_run *run, pixcheck_result *result);
__attribute__((warn_unused_result)) bool pixcheck_digest_equal(const uint8_t *digest, const uint8_t *expected);

#endif
