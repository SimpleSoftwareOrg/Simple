#ifndef LIB_FMT_JPEGWRITE_SRC_JPEGWRITE_INTERNAL_H
#define LIB_FMT_JPEGWRITE_SRC_JPEGWRITE_INTERNAL_H

#include "lib/fmt/jpegwrite/jpegwrite.h"

enum {
    JPEGWRITE_BLOCK_SIDE = 8,
    JPEGWRITE_BLOCK_VALUES = 64,
    JPEGWRITE_DC_SYMBOLS = 12,
    JPEGWRITE_AC_SYMBOLS = 162,
    JPEGWRITE_DHT_COUNTS = 16,
    JPEGWRITE_AC_LOOKUP = 256,
    JPEGWRITE_MARKER_PREFIX = 0xFF,
    JPEGWRITE_MARKER_STUFF = 0x00,
    JPEGWRITE_MARKER_SOI = 0xD8,
    JPEGWRITE_MARKER_EOI = 0xD9,
    JPEGWRITE_MARKER_APP0 = 0xE0,
    JPEGWRITE_MARKER_DQT = 0xDB,
    JPEGWRITE_MARKER_SOF0 = 0xC0,
    JPEGWRITE_MARKER_DHT = 0xC4,
    JPEGWRITE_MARKER_SOS = 0xDA,
    JPEGWRITE_COLOR_LUMA = 0,
    JPEGWRITE_COLOR_CB = 1,
    JPEGWRITE_COLOR_CR = 2
};

typedef struct jpegwrite_huff_table_t {
    uint8_t info;
    const uint8_t *counts;
    const uint8_t *symbols;
    uint32_t symbol_count;
} jpegwrite_huff_table_t;

typedef struct jpegwrite_huff_code_t {
    uint16_t bits;
    uint8_t length;
} jpegwrite_huff_code_t;

typedef struct jpegwrite_block_pos_t {
    uint32_t base_col;
    uint32_t channel;
} jpegwrite_block_pos_t;

__attribute__((warn_unused_result)) const uint8_t *jpegwrite_zigzag_table(void);
__attribute__((warn_unused_result)) uint8_t jpegwrite_byte(uint32_t value);
void jpegwrite_build_quant(uint32_t quality, uint8_t luma[JPEGWRITE_QUANT_VALUES],
                           uint8_t chroma[JPEGWRITE_QUANT_VALUES]);
__attribute__((warn_unused_result)) jpegwrite_huff_table_t jpegwrite_dht_entry(uint32_t index);
__attribute__((warn_unused_result)) jpegwrite_huff_code_t jpegwrite_dc_code(bool is_chroma, uint32_t category);
__attribute__((warn_unused_result)) jpegwrite_huff_code_t jpegwrite_ac_code(bool is_chroma, uint32_t symbol);

void jpegwrite_fill_block(const jpegwrite_work_t *work, jpegwrite_block_pos_t pos,
                          int32_t block[JPEGWRITE_BLOCK_VALUES]);
void jpegwrite_dct_quantize(int32_t block[JPEGWRITE_BLOCK_VALUES],
                            const uint8_t quant[JPEGWRITE_QUANT_VALUES]);

__attribute__((warn_unused_result)) bool jpegwrite_emit_byte(jpegwrite_work_t *work, uint8_t value);
__attribute__((warn_unused_result)) bool jpegwrite_emit_be16(jpegwrite_work_t *work, uint32_t value);
__attribute__((warn_unused_result)) bool jpegwrite_emit_bits(jpegwrite_work_t *work, uint32_t bits, uint32_t count);
__attribute__((warn_unused_result)) bool jpegwrite_flush_bits(jpegwrite_work_t *work);
__attribute__((warn_unused_result)) bool jpegwrite_write_headers(jpegwrite_work_t *work);
__attribute__((warn_unused_result)) bool jpegwrite_write_eoi(jpegwrite_work_t *work);

#endif
