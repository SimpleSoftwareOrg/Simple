#ifndef LIB_FMT_PNGROWS_PNGROWS_H
#define LIB_FMT_PNGROWS_PNGROWS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/inflate/inflate.h"

enum {
    PNGROWS_WIDTH_MAX = 4096,
    PNGROWS_HEIGHT_MAX = 4096,
    PNGROWS_IDAT_MAX = 1048576,
    PNGROWS_CHANNELS_RGB = 3,
    PNGROWS_CHANNELS_RGBA = 4,
    PNGROWS_CHANNELS_MAX = 4,
    PNGROWS_ROW_MAX = 16385
};

typedef enum pngrows_rc_t {
    PNGROWS_OK = 0,
    PNGROWS_BAD_SIGNATURE = 1,
    PNGROWS_TRUNCATED = 2,
    PNGROWS_BAD_CHUNK_LENGTH = 3,
    PNGROWS_BAD_CRC = 4,
    PNGROWS_IHDR_NOT_FIRST = 5,
    PNGROWS_BAD_IHDR_LENGTH = 6,
    PNGROWS_BAD_WIDTH = 7,
    PNGROWS_BAD_HEIGHT = 8,
    PNGROWS_BAD_BIT_DEPTH = 9,
    PNGROWS_BAD_COLOR_TYPE = 10,
    PNGROWS_BAD_COMPRESSION = 11,
    PNGROWS_BAD_FILTER_METHOD = 12,
    PNGROWS_BAD_INTERLACE = 13,
    PNGROWS_UNKNOWN_CRITICAL = 14,
    PNGROWS_PLTE_REFUSED = 15,
    PNGROWS_IDAT_NOT_CONSECUTIVE = 16,
    PNGROWS_IDAT_TOO_LARGE = 17,
    PNGROWS_MISSING_IDAT = 18,
    PNGROWS_MISSING_IEND = 19,
    PNGROWS_BAD_IEND_LENGTH = 20,
    PNGROWS_TRAILING_DATA = 21,
    PNGROWS_BAD_SIZE = 22,
    PNGROWS_BAD_FILTER = 23,
    PNGROWS_INFLATE_FAILED = 24,
    PNGROWS_SINK_REFUSED = 25,
    PNGROWS_ARG = 26
} pngrows_rc_t;

typedef struct pngrows_info_t {
    uint32_t width;
    uint32_t height;
} pngrows_info_t;

typedef bool (*pngrows_sink_fn)(void *context, uint32_t row, const uint8_t *rgb, size_t length);

typedef struct pngrows_request_t {
    pngrows_sink_fn sink;
    void *context;
    inflate_rc *inflate_code;
} pngrows_request_t;

typedef struct pngrows_work_t {
    inflate_state inflate;
    uint8_t idat[PNGROWS_IDAT_MAX];
    uint8_t row_a[PNGROWS_ROW_MAX];
    uint8_t row_b[PNGROWS_ROW_MAX];
} pngrows_work_t;

__attribute__((warn_unused_result)) pngrows_rc_t pngrows_info(const uint8_t *bytes, size_t length, pngrows_info_t *info);

__attribute__((warn_unused_result)) pngrows_rc_t pngrows_read(const uint8_t *bytes, size_t length, pngrows_work_t *work,
                                                              const pngrows_request_t *request);

#endif
