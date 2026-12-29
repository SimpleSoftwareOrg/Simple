#ifndef LIB_FMT_JPEGWRITE_JPEGWRITE_H
#define LIB_FMT_JPEGWRITE_JPEGWRITE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    JPEGWRITE_WIDTH_MIN = 1,
    JPEGWRITE_WIDTH_MAX = 4096,
    JPEGWRITE_HEIGHT_MIN = 1,
    JPEGWRITE_HEIGHT_MAX = 4096,
    JPEGWRITE_QUALITY_MIN = 1,
    JPEGWRITE_QUALITY_MAX = 100,
    JPEGWRITE_CHANNELS = 3,
    JPEGWRITE_STRIP_ROWS = 8,
    JPEGWRITE_ROW_BYTES_MAX = 12288,
    JPEGWRITE_QUANT_VALUES = 64
};

typedef enum jpegwrite_rc_t {
    JPEGWRITE_OK = 0,
    JPEGWRITE_ARG = 1,
    JPEGWRITE_BAD_WIDTH = 2,
    JPEGWRITE_BAD_HEIGHT = 3,
    JPEGWRITE_BAD_QUALITY = 4,
    JPEGWRITE_BUFFER_TOO_SMALL = 5,
    JPEGWRITE_NOT_STARTED = 6,
    JPEGWRITE_MISSING_ROWS = 7,
    JPEGWRITE_EXTRA_ROW = 8,
    JPEGWRITE_FINISHED = 9
} jpegwrite_rc_t;

typedef struct jpegwrite_request_t {
    uint32_t width;
    uint32_t height;
    uint32_t quality;
    uint8_t *output;
    size_t capacity;
} jpegwrite_request_t;

typedef struct jpegwrite_work_t {
    uint8_t *output;
    size_t capacity;
    size_t written;
    uint32_t width;
    uint32_t height;
    uint32_t quality;
    uint32_t rows_received;
    uint32_t strip_count;
    uint32_t bit_buffer;
    uint32_t bit_count;
    int32_t dc_prev[JPEGWRITE_CHANNELS];
    jpegwrite_rc_t status;
    bool started;
    bool finished;
    uint8_t quant_luma[JPEGWRITE_QUANT_VALUES];
    uint8_t quant_chroma[JPEGWRITE_QUANT_VALUES];
    uint8_t rows[JPEGWRITE_STRIP_ROWS][JPEGWRITE_ROW_BYTES_MAX];
} jpegwrite_work_t;

__attribute__((warn_unused_result)) jpegwrite_rc_t jpegwrite_begin(jpegwrite_work_t *work, const jpegwrite_request_t *request);
__attribute__((warn_unused_result)) jpegwrite_rc_t jpegwrite_row(jpegwrite_work_t *work, const uint8_t *rgb);
__attribute__((warn_unused_result)) jpegwrite_rc_t jpegwrite_end(jpegwrite_work_t *work, size_t *length);

#endif
