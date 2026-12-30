#ifndef LIB_FMT_CFF_TESTS_CFF_BUILDER_H
#define LIB_FMT_CFF_TESTS_CFF_BUILDER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/cff/cff.h"

typedef struct cff_buf_t {
    uint8_t *bytes;
    size_t capacity;
    size_t length;
    bool overflow;
} cff_buf_t;

typedef struct cff_bytes_t {
    const uint8_t *data;
    size_t length;
} cff_bytes_t;

typedef struct cff_table_cfg_t {
    uint8_t major;
    uint8_t minor;
    uint8_t hdr_size;
    uint8_t hdr_off_size;
    uint8_t idx_off_size;
    bool omit_charstrings;
    bool omit_private;
    bool empty_private;
    bool duplicate_private;
    bool has_local_subrs;
    cff_bytes_t top_prefix;
    cff_bytes_t priv_prefix;
    const cff_bytes_t *names;
    size_t name_count;
    const cff_bytes_t *strings;
    size_t string_count;
    const cff_bytes_t *gsubrs;
    size_t gsubr_count;
    const cff_bytes_t *glyphs;
    size_t glyph_count;
    const cff_bytes_t *lsubrs;
    size_t lsubr_count;
} cff_table_cfg_t;

void cff_buf_init(cff_buf_t *buf, uint8_t *storage, size_t capacity);
void cff_buf_byte(cff_buf_t *buf, uint8_t value);
void cff_buf_bytes(cff_buf_t *buf, const uint8_t *data, size_t length);
void cff_buf_u16_be(cff_buf_t *buf, uint16_t value);
void cff_buf_u32_be(cff_buf_t *buf, uint32_t value);
void cff_buf_off_be(cff_buf_t *buf, uint32_t value, uint8_t off_size);
void cff_buf_patch_u32_be(cff_buf_t *buf, size_t pos, uint32_t value);

void cff_buf_dict_i32(cff_buf_t *buf, int32_t value);
void cff_buf_cs_int(cff_buf_t *buf, int32_t whole);
void cff_buf_cs_fixed(cff_buf_t *buf, int32_t fixed);
void cff_buf_index(cff_buf_t *buf, const cff_bytes_t *items, size_t count, uint8_t off_size);

__attribute__((warn_unused_result)) cff_table_cfg_t cff_default_cfg(const cff_bytes_t *glyphs, size_t glyph_count);
__attribute__((warn_unused_result)) bool cff_build_table(cff_buf_t *buf, const cff_table_cfg_t *cfg);
__attribute__((warn_unused_result)) bool cff_build_simple_table(cff_buf_t *buf, const cff_bytes_t *glyphs, size_t glyph_count);

#endif
