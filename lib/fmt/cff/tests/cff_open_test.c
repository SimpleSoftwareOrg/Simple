#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cff/cff.h"
#include "lib/fmt/cff/tests/cff_builder.h"

static uint8_t open_table_buf[8192];
static cff_face_t open_face;
static cff_outline_t open_outline;
static const uint8_t OPEN_SPACE_GLYPH[1] = {14};

static cff_rc_t open_with_cfg(const cff_table_cfg_t *cfg) {
    cff_buf_t buf;
    cff_buf_init(&buf, open_table_buf, sizeof open_table_buf);
    if (!cff_build_table(&buf, cfg)) {
        return CFF_ARG;
    }
    return cff_open(&open_face, buf.bytes, buf.length);
}

static void cff_test_result_codes_open(ctest_t *test) {
    CHECK_EQ_I64(test, CFF_OK, 0);
    CHECK_EQ_I64(test, CFF_EMPTY_GLYPH, 1);
    CHECK_EQ_I64(test, CFF_ARG, 2);
    CHECK_EQ_I64(test, CFF_NOT_OPEN, 3);
    CHECK_EQ_I64(test, CFF_TABLE_TOO_LARGE, 4);
    CHECK_EQ_I64(test, CFF_TRUNCATED, 5);
    CHECK_EQ_I64(test, CFF_BAD_VERSION, 6);
    CHECK_EQ_I64(test, CFF_BAD_HEADER, 7);
    CHECK_EQ_I64(test, CFF_BAD_OFF_SIZE, 8);
    CHECK_EQ_I64(test, CFF_BAD_INDEX, 9);
    CHECK_EQ_I64(test, CFF_BAD_FONT_COUNT, 10);
    CHECK_EQ_I64(test, CFF_BAD_DICT, 11);
    CHECK_EQ_I64(test, CFF_CID_FONT, 12);
    CHECK_EQ_I64(test, CFF_BAD_CHARSTRING_TYPE, 13);
    CHECK_EQ_I64(test, CFF_BAD_FONT_MATRIX, 14);
    CHECK_EQ_I64(test, CFF_MISSING_CHARSTRINGS, 15);
    CHECK_EQ_I64(test, CFF_MISSING_PRIVATE, 16);
    CHECK_EQ_I64(test, CFF_DUPLICATE_PRIVATE, 17);
    CHECK_EQ_I64(test, CFF_BAD_OFFSET, 18);
    CHECK_EQ_I64(test, CFF_TOO_MANY_GLYPHS, 19);
}

static void cff_test_result_codes_exec(ctest_t *test) {
    CHECK_EQ_I64(test, CFF_BAD_GLYPH, 20);
    CHECK_EQ_I64(test, CFF_STACK_OVERFLOW, 21);
    CHECK_EQ_I64(test, CFF_STACK_UNDERFLOW, 22);
    CHECK_EQ_I64(test, CFF_BAD_OPERATOR, 23);
    CHECK_EQ_I64(test, CFF_BAD_CHARSTRING, 24);
    CHECK_EQ_I64(test, CFF_SEAC_REFUSED, 25);
    CHECK_EQ_I64(test, CFF_BAD_SUBR, 26);
    CHECK_EQ_I64(test, CFF_SUBR_DEPTH, 27);
    CHECK_EQ_I64(test, CFF_SUBR_RECURSION, 28);
    CHECK_EQ_I64(test, CFF_BAD_RETURN, 29);
    CHECK_EQ_I64(test, CFF_TOO_MANY_OPS, 30);
    CHECK_EQ_I64(test, CFF_TOO_MANY_STEPS, 31);
    CHECK_EQ_I64(test, CFF_TOO_MANY_HINTS, 32);
    CHECK_EQ_I64(test, CFF_COORD_OVERFLOW, 33);
    CHECK_EQ_I64(test, CFF_MISSING_ENDCHAR, 34);
}

static void cff_test_args_and_unopened_face(ctest_t *test) {
    CHECK_EQ_I64(test, cff_open(NULL, open_table_buf, 4u), 2);
    CHECK_EQ_I64(test, cff_open(&open_face, NULL, 4u), 2);
    CHECK_EQ_I64(test, cff_open(&open_face, NULL, 0u), 2);
    CHECK_EQ_I64(test, cff_outline(&open_face, 0u, NULL), 2);
    open_outline.count = 5u;
    CHECK_EQ_I64(test, cff_outline(NULL, 0u, &open_outline), 2);
    CHECK_EQ_U64(test, open_outline.count, 0u);
    open_outline.count = 5u;
    CHECK_EQ_I64(test, cff_outline(&open_face, 0u, &open_outline), 3);
    CHECK_EQ_U64(test, open_outline.count, 0u);
    CHECK_EQ_I64(test, cff_open(&open_face, open_table_buf, 3u), 5);
}

static void cff_test_header_checks(ctest_t *test) {
    cff_bytes_t glyph = {OPEN_SPACE_GLYPH, sizeof OPEN_SPACE_GLYPH};
    cff_table_cfg_t cfg = cff_default_cfg(&glyph, 1u);
    cfg.major = 2u;
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 6);
    cfg.major = 255u;
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 6);
    cfg.major = 1u;
    cfg.minor = 1u;
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 6);
    cfg.minor = 0u;
    cfg.hdr_size = 3u;
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 7);
    static const uint8_t hdr_too_long[] = {1, 0, 255, 1};
    CHECK_EQ_I64(test, cff_open(&open_face, hdr_too_long, sizeof hdr_too_long), 5);
    cfg.hdr_size = 6u;
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 0);
    cfg.hdr_size = 4u;
    cfg.hdr_off_size = 0u;
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 8);
    cfg.hdr_off_size = 5u;
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 8);
    cfg.hdr_off_size = 255u;
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 8);
}

static void cff_test_font_count_and_empty_indexes(ctest_t *test) {
    cff_bytes_t glyph = {OPEN_SPACE_GLYPH, sizeof OPEN_SPACE_GLYPH};
    const uint8_t name_one[1] = {'A'};
    const uint8_t name_two[1] = {'B'};
    cff_bytes_t two_names[2] = {{name_one, 1u}, {name_two, 1u}};
    cff_table_cfg_t cfg = cff_default_cfg(&glyph, 1u);
    cfg.names = two_names;
    cfg.name_count = 2u;
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 10);
    cfg.name_count = 0u;
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 10);
    cfg.names = NULL;
    cfg.glyph_count = 0u;
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 15);
    static const uint8_t top_two[] = {
        1, 0, 4, 1, 0, 1, 1, 1, 2, 'F', 0, 2, 1, 1, 2, 3, 14, 14, 0, 0, 0, 0
    };
    CHECK_EQ_I64(test, cff_open(&open_face, top_two, sizeof top_two), 10);
}

static void cff_test_index_off_sizes_and_bad_offsets(ctest_t *test) {
    cff_bytes_t glyph = {OPEN_SPACE_GLYPH, sizeof OPEN_SPACE_GLYPH};
    cff_table_cfg_t cfg = cff_default_cfg(&glyph, 1u);
    for (uint8_t off_size = 1u; off_size <= 4u; off_size++) {
        cfg.idx_off_size = off_size;
        CHECK_EQ_I64(test, open_with_cfg(&cfg), 0);
        CHECK_EQ_I64(test, cff_outline(&open_face, 0u, &open_outline), 1);
    }
    static const uint8_t off_zero[] = {1, 0, 4, 1, 0, 1, 0, 1, 2, 'F'};
    CHECK_EQ_I64(test, cff_open(&open_face, off_zero, sizeof off_zero), 8);
    static const uint8_t off_five[] = {1, 0, 4, 1, 0, 1, 5, 1, 2, 'F'};
    CHECK_EQ_I64(test, cff_open(&open_face, off_five, sizeof off_five), 8);
    static const uint8_t first_not_one[] = {1, 0, 4, 1, 0, 1, 1, 2, 3, 'F', 'G'};
    CHECK_EQ_I64(test, cff_open(&open_face, first_not_one, sizeof first_not_one), 9);
    static const uint8_t first_zero[] = {1, 0, 4, 1, 0, 1, 1, 0, 1, 'F'};
    CHECK_EQ_I64(test, cff_open(&open_face, first_zero, sizeof first_zero), 9);
    static const uint8_t going_down[] = {1, 0, 4, 1, 0, 2, 1, 1, 3, 2, 'F', 'G'};
    CHECK_EQ_I64(test, cff_open(&open_face, going_down, sizeof going_down), 9);
    static const uint8_t down_in_str[] = {
        1, 0, 4, 1, 0, 1, 1, 1, 2, 'F', 0, 1, 1, 1, 2, 14, 0, 2, 1, 1, 3, 2, 'A', 'B', 0, 0
    };
    CHECK_EQ_I64(test, cff_open(&open_face, down_in_str, sizeof down_in_str), 9);
    static const uint8_t max_u32_off[] = {
        1, 0, 4, 1, 0, 1, 4, 0, 0, 0, 1, 0xFF, 0xFF, 0xFF, 0xFF, 'F'
    };
    CHECK_EQ_I64(test, cff_open(&open_face, max_u32_off, sizeof max_u32_off), 9);
}

static void cff_test_top_dict_refusals(ctest_t *test) {
    cff_bytes_t glyph = {OPEN_SPACE_GLYPH, sizeof OPEN_SPACE_GLYPH};
    cff_table_cfg_t cfg = cff_default_cfg(&glyph, 1u);
    const uint8_t ros[] = {139, 139, 139, 12, 30};
    cfg.top_prefix = (cff_bytes_t){ros, sizeof ros};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 12);
    const uint8_t fd_array[] = {139, 12, 36};
    cfg.top_prefix = (cff_bytes_t){fd_array, sizeof fd_array};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 12);
    const uint8_t type_one[] = {140, 12, 6};
    cfg.top_prefix = (cff_bytes_t){type_one, sizeof type_one};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 13);
    const uint8_t type_two[] = {141, 12, 6};
    cfg.top_prefix = (cff_bytes_t){type_two, sizeof type_two};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 0);
    const uint8_t type_real[] = {30, 0x2F, 12, 6};
    cfg.top_prefix = (cff_bytes_t){type_real, sizeof type_real};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 11);
    const uint8_t dup_type[] = {141, 12, 6, 141, 12, 6};
    cfg.top_prefix = (cff_bytes_t){dup_type, sizeof dup_type};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 11);
}

static void cff_test_font_matrix(ctest_t *test) {
    cff_bytes_t glyph = {OPEN_SPACE_GLYPH, sizeof OPEN_SPACE_GLYPH};
    cff_table_cfg_t cfg = cff_default_cfg(&glyph, 1u);
    const uint8_t valid_matrix[] = {
        30, 0x0A, 0x00, 0x1F, 139, 30, 0xE0, 0xA0, 0xFF, 30, 0x1C, 0x3F, 139, 139, 12, 7
    };
    cfg.top_prefix = (cff_bytes_t){valid_matrix, sizeof valid_matrix};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 0);
    const uint8_t scale_two[] = {
        30, 0x0A, 0x00, 0x2F, 139, 139, 30, 0x0A, 0x00, 0x1F, 139, 139, 12, 7
    };
    cfg.top_prefix = (cff_bytes_t){scale_two, sizeof scale_two};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 14);
    const uint8_t extra_digit[] = {
        30, 0x0A, 0x00, 0x10, 0x00, 0x01, 0xFF, 139, 139, 30, 0xA0, 0x01, 0xFF, 139, 139, 12, 7
    };
    cfg.top_prefix = (cff_bytes_t){extra_digit, sizeof extra_digit};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 14);
    const uint8_t shifted[] = {
        30, 0x1C, 0x3F, 139, 139, 30, 0x1C, 0x3F, 140, 139, 12, 7
    };
    cfg.top_prefix = (cff_bytes_t){shifted, sizeof shifted};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 14);
}

static void cff_test_bcd_real_syntax(ctest_t *test) {
    cff_bytes_t glyph = {OPEN_SPACE_GLYPH, sizeof OPEN_SPACE_GLYPH};
    cff_table_cfg_t cfg = cff_default_cfg(&glyph, 1u);
    const uint8_t bad_bcd_res[] = {30, 0x1D, 0xFF, 0};
    cfg.top_prefix = (cff_bytes_t){bad_bcd_res, sizeof bad_bcd_res};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 11);
    const uint8_t bad_bcd_pad[] = {30, 0x10, 0xF0, 0};
    cfg.top_prefix = (cff_bytes_t){bad_bcd_pad, sizeof bad_bcd_pad};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 11);
    const uint8_t bad_bcd_dot[] = {30, 0xAF, 0};
    cfg.top_prefix = (cff_bytes_t){bad_bcd_dot, sizeof bad_bcd_dot};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 11);
    const uint8_t bad_bcd_exp[] = {30, 0x1B, 0xFF, 0};
    cfg.top_prefix = (cff_bytes_t){bad_bcd_exp, sizeof bad_bcd_exp};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 11);
}

static void cff_test_dict_truncation_and_reserved(ctest_t *test) {
    cff_bytes_t glyph = {OPEN_SPACE_GLYPH, sizeof OPEN_SPACE_GLYPH};
    cff_table_cfg_t cfg = cff_default_cfg(&glyph, 1u);
    cfg.omit_charstrings = true;
    cfg.omit_private = true;
    const uint8_t cut_short[] = {28, 0x01};
    cfg.top_prefix = (cff_bytes_t){cut_short, sizeof cut_short};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 11);
    const uint8_t cut_long[] = {29, 0x01, 0x02, 0x03};
    cfg.top_prefix = (cff_bytes_t){cut_long, sizeof cut_long};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 11);
    const uint8_t cut_real[] = {30, 0x12, 0x34};
    cfg.top_prefix = (cff_bytes_t){cut_real, sizeof cut_real};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 11);
    const uint8_t cut_two[] = {247};
    cfg.top_prefix = (cff_bytes_t){cut_two, sizeof cut_two};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 11);
    const uint8_t reserved[] = {31, 0};
    cfg.top_prefix = (cff_bytes_t){reserved, sizeof reserved};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 11);
    const uint8_t leftover[] = {140};
    cfg.top_prefix = (cff_bytes_t){leftover, sizeof leftover};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 11);
    const uint8_t cut_esc[] = {12};
    cfg.top_prefix = (cff_bytes_t){cut_esc, sizeof cut_esc};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 11);
}

static void cff_test_private_and_subrs_offsets(ctest_t *test) {
    cff_bytes_t glyph = {OPEN_SPACE_GLYPH, sizeof OPEN_SPACE_GLYPH};
    cff_table_cfg_t cfg = cff_default_cfg(&glyph, 1u);
    cfg.omit_private = true;
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 16);
    cfg.omit_private = false;
    cfg.duplicate_private = true;
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 17);
    cfg.duplicate_private = false;
    cfg.empty_private = false;
    const uint8_t subr_outside[] = {29, 0x00, 0x01, 0x00, 0x00, 19};
    cfg.priv_prefix = (cff_bytes_t){subr_outside, sizeof subr_outside};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 18);
    const uint8_t subr_zero[] = {139, 19};
    cfg.priv_prefix = (cff_bytes_t){subr_zero, sizeof subr_zero};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 18);
    const uint8_t subr_neg[] = {29, 0x80, 0x00, 0x00, 0x00, 19};
    cfg.priv_prefix = (cff_bytes_t){subr_neg, sizeof subr_neg};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 18);
    const uint8_t priv_in_priv[] = {139, 139, 18};
    cfg.priv_prefix = (cff_bytes_t){priv_in_priv, sizeof priv_in_priv};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 11);
}

static void cff_test_max_private_and_charstrings_offsets(ctest_t *test) {
    cff_bytes_t glyph = {OPEN_SPACE_GLYPH, sizeof OPEN_SPACE_GLYPH};
    cff_table_cfg_t cfg = cff_default_cfg(&glyph, 1u);
    cfg.omit_charstrings = true;
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 15);
    const uint8_t cs_max[] = {29, 0x7F, 0xFF, 0xFF, 0xFF, 17};
    cfg.top_prefix = (cff_bytes_t){cs_max, sizeof cs_max};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 18);
    const uint8_t cs_neg[] = {29, 0x80, 0x00, 0x00, 0x00, 17};
    cfg.top_prefix = (cff_bytes_t){cs_neg, sizeof cs_neg};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 18);
    cfg.omit_charstrings = false;
    cfg.omit_private = true;
    const uint8_t priv_max[] = {29, 0x7F, 0xFF, 0xFF, 0xFF, 140, 18};
    cfg.top_prefix = (cff_bytes_t){priv_max, sizeof priv_max};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 18);
    const uint8_t priv_off_max[] = {140, 29, 0x7F, 0xFF, 0xFF, 0xFF, 18};
    cfg.top_prefix = (cff_bytes_t){priv_off_max, sizeof priv_off_max};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 18);
    const uint8_t priv_empty_bad_off[] = {139, 144, 18};
    cfg.top_prefix = (cff_bytes_t){priv_empty_bad_off, sizeof priv_empty_bad_off};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 18);
    const uint8_t priv_neg_size[] = {29, 0x80, 0x00, 0x00, 0x00, 139, 18};
    cfg.top_prefix = (cff_bytes_t){priv_neg_size, sizeof priv_neg_size};
    CHECK_EQ_I64(test, open_with_cfg(&cfg), 18);
}

CTEST_SUITE("cff_open",
    {"result_codes_open", cff_test_result_codes_open},
    {"result_codes_exec", cff_test_result_codes_exec},
    {"args_and_unopened_face", cff_test_args_and_unopened_face},
    {"header_checks", cff_test_header_checks},
    {"font_count_and_empty_indexes", cff_test_font_count_and_empty_indexes},
    {"index_off_sizes_and_bad_offsets", cff_test_index_off_sizes_and_bad_offsets},
    {"top_dict_refusals", cff_test_top_dict_refusals},
    {"font_matrix", cff_test_font_matrix},
    {"bcd_real_syntax", cff_test_bcd_real_syntax},
    {"dict_truncation_and_reserved", cff_test_dict_truncation_and_reserved},
    {"private_and_subrs_offsets", cff_test_private_and_subrs_offsets},
    {"max_private_and_charstrings_offsets", cff_test_max_private_and_charstrings_offsets})
