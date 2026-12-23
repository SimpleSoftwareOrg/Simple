#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cff/cff.h"
#include "lib/fmt/cff/tests/cff_builder.h"

static uint8_t trunc_table_buf[4096];
static uint8_t trunc_copy_buf[4096];
static cff_face_t trunc_face;
static cff_outline_t trunc_expected;
static cff_outline_t trunc_actual;

static bool trunc_outlines_equal(const cff_outline_t *left, const cff_outline_t *right) {
    if (left->count != right->count) {
        return false;
    }
    for (uint32_t slot = 0; slot < left->count; slot++) {
        if (left->steps[slot].kind != right->steps[slot].kind) {
            return false;
        }
        for (uint32_t point = 0; point < 3u; point++) {
            if (left->steps[slot].points[point].coord_x != right->steps[slot].points[point].coord_x ||
                left->steps[slot].points[point].coord_y != right->steps[slot].points[point].coord_y) {
                return false;
            }
        }
    }
    return true;
}

static const uint8_t TRUNC_MATRIX[] = {
    30, 0x0A, 0x00, 0x1F, 139, 139, 30, 0x1C, 0x3F, 139, 139, 12, 7
};
static const uint8_t TRUNC_PRIV[] = {149, 20, 159, 21};
static const uint8_t TRUNC_STR[] = {'s', 't', 'r'};
static const uint8_t TRUNC_GSUBR[] = {149, 139, 5, 11};
static const uint8_t TRUNC_LSUBR[] = {32, 29, 11};
static const uint8_t TRUNC_GLYPH[] = {
    140, 140, 140, 140, 140, 140, 140, 140, 140, 140, 18,
    140, 140, 140, 140, 140, 140, 140, 140, 19, 0xFF, 0x80,
    139, 139, 21, 32, 10, 149, 149, 149, 149, 141, 30,
    149, 149, 144, 149, 149, 149, 149, 12, 34, 14
};

static size_t trunc_build_rich(void) {
    cff_bytes_t strings[1] = {{TRUNC_STR, sizeof TRUNC_STR}};
    cff_bytes_t gsubrs[1] = {{TRUNC_GSUBR, sizeof TRUNC_GSUBR}};
    cff_bytes_t lsubrs[1] = {{TRUNC_LSUBR, sizeof TRUNC_LSUBR}};
    cff_bytes_t glyphs[1] = {{TRUNC_GLYPH, sizeof TRUNC_GLYPH}};
    cff_table_cfg_t cfg = cff_default_cfg(glyphs, 1u);
    cfg.hdr_size = 6u;
    cfg.empty_private = false;
    cfg.has_local_subrs = true;
    cfg.top_prefix = (cff_bytes_t){TRUNC_MATRIX, sizeof TRUNC_MATRIX};
    cfg.priv_prefix = (cff_bytes_t){TRUNC_PRIV, sizeof TRUNC_PRIV};
    cfg.strings = strings;
    cfg.string_count = 1u;
    cfg.gsubrs = gsubrs;
    cfg.gsubr_count = 1u;
    cfg.lsubrs = lsubrs;
    cfg.lsubr_count = 1u;
    cff_buf_t buf;
    cff_buf_init(&buf, trunc_table_buf, sizeof trunc_table_buf);
    return cff_build_table(&buf, &cfg) ? buf.length : 0u;
}

static void cff_test_cut_every_byte_position(ctest_t *test) {
    size_t table_len = trunc_build_rich();
    CHECK(test, table_len > 40u);
    CHECK_EQ_I64(test, cff_open(&trunc_face, trunc_table_buf, table_len), 0);
    CHECK_EQ_I64(test, cff_outline(&trunc_face, 0u, &trunc_expected), 0);
    CHECK_EQ_U64(test, trunc_expected.count, 5u);

    for (size_t cut = 0; cut < table_len; cut++) {
        memcpy(trunc_copy_buf, trunc_table_buf, cut);
        cff_rc_t open_rc = cff_open(&trunc_face, trunc_copy_buf, cut);
        if (open_rc != CFF_OK) {
            trunc_actual.count = 3u;
            CHECK(test, cff_outline(&trunc_face, 0u, &trunc_actual) != CFF_OK);
            CHECK_EQ_U64(test, trunc_actual.count, 0u);
        } else {
            cff_rc_t out_rc = cff_outline(&trunc_face, 0u, &trunc_actual);
            CHECK_EQ_I64(test, out_rc, 0);
            CHECK(test, trunc_outlines_equal(&trunc_expected, &trunc_actual));
        }
    }
}

static void cff_test_cut_inside_trailing_padding(ctest_t *test) {
    size_t table_len = trunc_build_rich();
    CHECK(test, table_len > 40u);
    memset(trunc_table_buf + table_len, 0xAB, 4u);
    CHECK_EQ_I64(test, cff_open(&trunc_face, trunc_table_buf, table_len + 4u), 0);
    CHECK_EQ_I64(test, cff_outline(&trunc_face, 0u, &trunc_expected), 0);

    for (size_t cut = table_len; cut <= table_len + 4u; cut++) {
        CHECK_EQ_I64(test, cff_open(&trunc_face, trunc_table_buf, cut), 0);
        CHECK_EQ_I64(test, cff_outline(&trunc_face, 0u, &trunc_actual), 0);
        CHECK(test, trunc_outlines_equal(&trunc_expected, &trunc_actual));
    }
    CHECK(test, cff_open(&trunc_face, trunc_table_buf, table_len - 1u) != CFF_OK);
}

CTEST_SUITE("cff_truncate",
    {"cut_every_byte_position", cff_test_cut_every_byte_position},
    {"cut_inside_trailing_padding", cff_test_cut_inside_trailing_padding})
