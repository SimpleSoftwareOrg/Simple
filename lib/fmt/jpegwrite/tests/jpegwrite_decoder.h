#ifndef LIB_FMT_JPEGWRITE_TESTS_JPEGWRITE_DECODER_H
#define LIB_FMT_JPEGWRITE_TESTS_JPEGWRITE_DECODER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    JPEGWRITE_DEC_OK = 0,
    JPEGWRITE_DEC_BAD_ARG = 1,
    JPEGWRITE_DEC_TRUNCATED = 2,
    JPEGWRITE_DEC_BAD_MARKER = 3,
    JPEGWRITE_DEC_BAD_SEGMENT = 4,
    JPEGWRITE_DEC_BAD_HUFF = 5,
    JPEGWRITE_DEC_BAD_DATA = 6,
    JPEGWRITE_DEC_TRAILING = 7,
    JPEGWRITE_DEC_MARKERS_MAX = 8
};

typedef struct jpegwrite_dec_huff_t {
    uint8_t counts[16];
    uint8_t symbols[162];
    uint32_t symbol_count;
    int32_t min_code[17];
    int32_t max_code[17];
    uint32_t val_offset[17];
    bool present;
} jpegwrite_dec_huff_t;

typedef struct jpegwrite_dec_stats_t {
    uint32_t width;
    uint32_t height;
    uint32_t stuffed_bytes;
    uint32_t zrl_count;
    uint32_t max_zero_run_before_last;
    uint32_t zero_run_62_hits;
    uint32_t marker_count;
    uint8_t marker_order[JPEGWRITE_DEC_MARKERS_MAX];
    uint8_t app0[14];
    uint8_t sof0_precision;
    uint8_t sof0_components[10];
    uint8_t quant_tables[2][64];
    bool quant_present[2];
    jpegwrite_dec_huff_t huff[4];
} jpegwrite_dec_stats_t;

typedef struct jpegwrite_dec_state_t {
    const uint8_t *bytes;
    size_t length;
    size_t position;
    uint32_t bit_buffer;
    uint32_t bit_count;
    int32_t dc_prev[3];
    uint8_t comp_dc_sel[3];
    uint8_t comp_ac_sel[3];
    uint8_t comp_quant[3];
    uint32_t blocks_x;
    uint32_t blocks_y;
    uint8_t *rgb_out;
    size_t rgb_cap;
    int32_t coeffs[64];
    double temp[64];
    double planes[3][64];
    jpegwrite_dec_stats_t stats;
} jpegwrite_dec_state_t;

__attribute__((warn_unused_result)) uint32_t jpegwrite_dec_record_marker(jpegwrite_dec_state_t *state, uint8_t marker);
__attribute__((warn_unused_result)) uint32_t jpegwrite_dec_dispatch(jpegwrite_dec_state_t *state, uint8_t marker);
__attribute__((warn_unused_result)) uint32_t jpegwrite_dec_headers(jpegwrite_dec_state_t *state);
__attribute__((warn_unused_result)) uint32_t jpegwrite_dec_check_tables(const jpegwrite_dec_state_t *state);
__attribute__((warn_unused_result)) uint32_t jpegwrite_dec_decode(jpegwrite_dec_state_t *state, const uint8_t *bytes,
                                                                  size_t length, uint8_t *rgb_out);

#endif
