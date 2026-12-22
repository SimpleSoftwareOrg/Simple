#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cff/cff.h"
#include "lib/fmt/cff/tests/cff_builder.h"

static uint8_t shapes_table_buf[8192];
static cff_face_t shapes_face;
static cff_outline_t shapes_outline;

static cff_rc_t shapes_run_glyph(const uint8_t *program, size_t program_len) {
    cff_bytes_t glyph = {program, program_len};
    cff_buf_t buf;
    cff_buf_init(&buf, shapes_table_buf, sizeof shapes_table_buf);
    if (!cff_build_simple_table(&buf, &glyph, 1u)) {
        return CFF_ARG;
    }
    cff_rc_t open_rc = cff_open(&shapes_face, buf.bytes, buf.length);
    if (open_rc != CFF_OK) {
        return open_rc;
    }
    return cff_outline(&shapes_face, 0u, &shapes_outline);
}

static void shapes_check_pt(ctest_t *test, cff_point_t point, int32_t expect_x, int32_t expect_y) {
    CHECK_EQ_I64(test, point.coord_x, expect_x);
    CHECK_EQ_I64(test, point.coord_y, expect_y);
}

static void shapes_check_move(ctest_t *test, uint32_t slot, int32_t expect_x, int32_t expect_y) {
    CHECK_EQ_I64(test, shapes_outline.steps[slot].kind, 0);
    shapes_check_pt(test, shapes_outline.steps[slot].points[0], expect_x, expect_y);
    shapes_check_pt(test, shapes_outline.steps[slot].points[1], 0, 0);
    shapes_check_pt(test, shapes_outline.steps[slot].points[2], 0, 0);
}

static void shapes_check_line(ctest_t *test, uint32_t slot, int32_t expect_x, int32_t expect_y) {
    CHECK_EQ_I64(test, shapes_outline.steps[slot].kind, 1);
    shapes_check_pt(test, shapes_outline.steps[slot].points[0], expect_x, expect_y);
    shapes_check_pt(test, shapes_outline.steps[slot].points[1], 0, 0);
    shapes_check_pt(test, shapes_outline.steps[slot].points[2], 0, 0);
}

static void shapes_check_curve(ctest_t *test, uint32_t slot, const int32_t expect[6]) {
    CHECK_EQ_I64(test, shapes_outline.steps[slot].kind, 2);
    shapes_check_pt(test, shapes_outline.steps[slot].points[0], expect[0], expect[1]);
    shapes_check_pt(test, shapes_outline.steps[slot].points[1], expect[2], expect[3]);
    shapes_check_pt(test, shapes_outline.steps[slot].points[2], expect[4], expect[5]);
}

static void cff_test_box_and_linetos(ctest_t *test) {
    const uint8_t box[] = {149, 159, 21, 189, 139, 5, 169, 6, 139, 119, 5, 109, 7, 14};
    CHECK_EQ_I64(test, shapes_run_glyph(box, sizeof box), 0);
    CHECK_EQ_U64(test, shapes_outline.count, 5u);
    shapes_check_move(test, 0u, 2560, 5120);
    shapes_check_line(test, 1u, 15360, 5120);
    shapes_check_line(test, 2u, 23040, 5120);
    shapes_check_line(test, 3u, 23040, 0);
    shapes_check_line(test, 4u, 23040, -7680);
}

static void cff_test_alternating_linetos(ctest_t *test) {
    const uint8_t lines[] = {139, 139, 21, 149, 159, 169, 6, 149, 159, 169, 7, 14};
    CHECK_EQ_I64(test, shapes_run_glyph(lines, sizeof lines), 0);
    CHECK_EQ_U64(test, shapes_outline.count, 7u);
    shapes_check_line(test, 1u, 2560, 0);
    shapes_check_line(test, 2u, 2560, 5120);
    shapes_check_line(test, 3u, 10240, 5120);
    shapes_check_line(test, 4u, 10240, 7680);
    shapes_check_line(test, 5u, 15360, 7680);
    shapes_check_line(test, 6u, 15360, 15360);
}

static void cff_test_empty_glyph_space(ctest_t *test) {
    const uint8_t plain_space[] = {14};
    const uint8_t width_space[] = {28, 1, 244, 14};
    shapes_outline.count = 7u;
    CHECK_EQ_I64(test, shapes_run_glyph(plain_space, sizeof plain_space), 1);
    CHECK_EQ_U64(test, shapes_outline.count, 0u);
    shapes_outline.count = 7u;
    CHECK_EQ_I64(test, shapes_run_glyph(width_space, sizeof width_space), 1);
    CHECK_EQ_U64(test, shapes_outline.count, 0u);
}

static void cff_test_rrcurveto_rcurveline_rlinecurve(ctest_t *test) {
    const uint8_t prog[] = {
        139, 139, 21,
        140, 141, 142, 143, 144, 145, 8,
        140, 140, 140, 140, 140, 140, 149, 159, 24,
        141, 142, 140, 140, 140, 140, 140, 140, 25,
        14
    };
    CHECK_EQ_I64(test, shapes_run_glyph(prog, sizeof prog), 0);
    CHECK_EQ_U64(test, shapes_outline.count, 6u);
    const int32_t curve_one[6] = {256, 512, 1024, 1536, 2304, 3072};
    const int32_t curve_two[6] = {2560, 3328, 2816, 3584, 3072, 3840};
    const int32_t curve_three[6] = {6400, 9984, 6656, 10240, 6912, 10496};
    shapes_check_curve(test, 1u, curve_one);
    shapes_check_curve(test, 2u, curve_two);
    shapes_check_line(test, 3u, 5632, 8960);
    shapes_check_line(test, 4u, 6144, 9728);
    shapes_check_curve(test, 5u, curve_three);
}

static void cff_test_vvcurveto_and_hhcurveto(ctest_t *test) {
    const uint8_t prog[] = {
        139, 139, 21,
        149, 159, 169, 179, 26,
        140, 149, 159, 169, 179, 149, 159, 169, 179, 26,
        149, 159, 169, 179, 27,
        141, 149, 159, 169, 179, 27,
        14
    };
    CHECK_EQ_I64(test, shapes_run_glyph(prog, sizeof prog), 0);
    CHECK_EQ_U64(test, shapes_outline.count, 6u);
    const int32_t vv_four[6] = {0, 2560, 5120, 10240, 5120, 20480};
    const int32_t vv_five_a[6] = {5376, 23040, 10496, 30720, 10496, 40960};
    const int32_t vv_five_b[6] = {10496, 43520, 15616, 51200, 15616, 61440};
    const int32_t hh_four[6] = {18176, 61440, 23296, 69120, 33536, 69120};
    const int32_t hh_five[6] = {36096, 69632, 41216, 77312, 51456, 77312};
    shapes_check_curve(test, 1u, vv_four);
    shapes_check_curve(test, 2u, vv_five_a);
    shapes_check_curve(test, 3u, vv_five_b);
    shapes_check_curve(test, 4u, hh_four);
    shapes_check_curve(test, 5u, hh_five);
}

static void cff_test_vhcurveto_four_five_eight_nine(ctest_t *test) {
    const uint8_t prog[] = {
        139, 139, 21,
        149, 149, 149, 149, 30,
        149, 149, 149, 149, 141, 30,
        149, 149, 149, 149, 149, 149, 149, 149, 30,
        149, 149, 149, 149, 149, 149, 149, 149, 142, 30,
        14
    };
    CHECK_EQ_I64(test, shapes_run_glyph(prog, sizeof prog), 0);
    CHECK_EQ_U64(test, shapes_outline.count, 7u);
    const int32_t vh_four[6] = {0, 2560, 2560, 5120, 5120, 5120};
    const int32_t vh_five[6] = {5120, 7680, 7680, 10240, 10240, 10752};
    const int32_t vh_eight_a[6] = {10240, 13312, 12800, 15872, 15360, 15872};
    const int32_t vh_eight_b[6] = {17920, 15872, 20480, 18432, 20480, 20992};
    const int32_t vh_nine_b[6] = {28160, 26112, 30720, 28672, 31488, 31232};
    shapes_check_curve(test, 1u, vh_four);
    shapes_check_curve(test, 2u, vh_five);
    shapes_check_curve(test, 3u, vh_eight_a);
    shapes_check_curve(test, 4u, vh_eight_b);
    shapes_check_curve(test, 6u, vh_nine_b);
}

static void cff_test_hvcurveto_four_five_eight_nine(ctest_t *test) {
    const uint8_t prog[] = {
        139, 139, 21,
        149, 149, 149, 149, 31,
        149, 149, 149, 149, 141, 31,
        149, 149, 149, 149, 149, 149, 149, 149, 31,
        149, 149, 149, 149, 149, 149, 149, 149, 142, 31,
        14
    };
    CHECK_EQ_I64(test, shapes_run_glyph(prog, sizeof prog), 0);
    CHECK_EQ_U64(test, shapes_outline.count, 7u);
    const int32_t hv_four[6] = {2560, 0, 5120, 2560, 5120, 5120};
    const int32_t hv_five[6] = {7680, 5120, 10240, 7680, 10752, 10240};
    const int32_t hv_eight_a[6] = {13312, 10240, 15872, 12800, 15872, 15360};
    const int32_t hv_eight_b[6] = {15872, 17920, 18432, 20480, 20992, 20480};
    const int32_t hv_nine_b[6] = {26112, 28160, 28672, 30720, 31232, 31488};
    shapes_check_curve(test, 1u, hv_four);
    shapes_check_curve(test, 2u, hv_five);
    shapes_check_curve(test, 3u, hv_eight_a);
    shapes_check_curve(test, 4u, hv_eight_b);
    shapes_check_curve(test, 6u, hv_nine_b);
}

static void cff_test_flex_forms(ctest_t *test) {
    const uint8_t hflex_prog[] = {139, 149, 21, 149, 149, 144, 149, 149, 149, 149, 12, 34, 14};
    CHECK_EQ_I64(test, shapes_run_glyph(hflex_prog, sizeof hflex_prog), 0);
    CHECK_EQ_U64(test, shapes_outline.count, 3u);
    const int32_t hf_one[6] = {2560, 2560, 5120, 3840, 7680, 3840};
    const int32_t hf_two[6] = {10240, 3840, 12800, 2560, 15360, 2560};
    shapes_check_curve(test, 1u, hf_one);
    shapes_check_curve(test, 2u, hf_two);

    const uint8_t flex_prog[] = {
        139, 139, 21, 149, 140, 149, 141, 149, 139, 149, 139, 149, 137, 149, 138, 189, 12, 35, 14
    };
    CHECK_EQ_I64(test, shapes_run_glyph(flex_prog, sizeof flex_prog), 0);
    const int32_t fl_one[6] = {2560, 256, 5120, 768, 7680, 768};
    const int32_t fl_two[6] = {10240, 768, 12800, 256, 15360, 0};
    shapes_check_curve(test, 1u, fl_one);
    shapes_check_curve(test, 2u, fl_two);

    const uint8_t hflex1_prog[] = {139, 149, 21, 149, 141, 149, 142, 149, 149, 149, 137, 149, 12, 36, 14};
    CHECK_EQ_I64(test, shapes_run_glyph(hflex1_prog, sizeof hflex1_prog), 0);
    const int32_t h1_one[6] = {2560, 3072, 5120, 3840, 7680, 3840};
    const int32_t h1_two[6] = {10240, 3840, 12800, 3328, 15360, 2560};
    shapes_check_curve(test, 1u, h1_one);
    shapes_check_curve(test, 2u, h1_two);
}

static void cff_test_flex1_branches(ctest_t *test) {
    const uint8_t horiz_prog[] = {
        139, 149, 21, 149, 140, 149, 140, 149, 139, 149, 139, 149, 138, 149, 12, 37, 14
    };
    CHECK_EQ_I64(test, shapes_run_glyph(horiz_prog, sizeof horiz_prog), 0);
    const int32_t h_end[6] = {10240, 3072, 12800, 2816, 15360, 2560};
    shapes_check_curve(test, 2u, h_end);

    const uint8_t vert_prog[] = {
        149, 139, 21, 140, 149, 140, 149, 139, 149, 139, 149, 138, 149, 149, 12, 37, 14
    };
    CHECK_EQ_I64(test, shapes_run_glyph(vert_prog, sizeof vert_prog), 0);
    const int32_t v_end[6] = {3072, 10240, 2816, 12800, 2560, 15360};
    shapes_check_curve(test, 2u, v_end);

    const uint8_t tie_prog[] = {
        149, 149, 21, 141, 141, 141, 141, 141, 141, 141, 141, 141, 141, 159, 12, 37, 14
    };
    CHECK_EQ_I64(test, shapes_run_glyph(tie_prog, sizeof tie_prog), 0);
    const int32_t tie_end[6] = {4608, 4608, 5120, 5120, 2560, 10240};
    shapes_check_curve(test, 2u, tie_end);
}

static void cff_test_nested_global_and_local_subrs(ctest_t *test) {
    const uint8_t gsubr_leaf[] = {149, 139, 5, 11};
    const uint8_t lsubr_mid[] = {32, 29, 139, 149, 5, 11};
    const uint8_t gsubr_top[] = {32, 10, 11};
    const uint8_t glyph[] = {139, 139, 21, 32, 29, 33, 29, 14};
    cff_bytes_t gsubrs[2] = {{gsubr_leaf, sizeof gsubr_leaf}, {gsubr_top, sizeof gsubr_top}};
    cff_bytes_t lsubrs[1] = {{lsubr_mid, sizeof lsubr_mid}};
    cff_bytes_t glyphs[1] = {{glyph, sizeof glyph}};
    cff_table_cfg_t cfg = cff_default_cfg(glyphs, 1u);
    cfg.empty_private = false;
    cfg.has_local_subrs = true;
    cfg.gsubrs = gsubrs;
    cfg.gsubr_count = 2u;
    cfg.lsubrs = lsubrs;
    cfg.lsubr_count = 1u;
    cff_buf_t buf;
    cff_buf_init(&buf, shapes_table_buf, sizeof shapes_table_buf);
    CHECK(test, cff_build_table(&buf, &cfg));
    CHECK_EQ_I64(test, cff_open(&shapes_face, buf.bytes, buf.length), 0);
    CHECK_EQ_I64(test, cff_outline(&shapes_face, 0u, &shapes_outline), 0);
    CHECK_EQ_U64(test, shapes_outline.count, 4u);
    shapes_check_line(test, 1u, 2560, 0);
    shapes_check_line(test, 2u, 5120, 0);
    shapes_check_line(test, 3u, 5120, 2560);
}

static void cff_test_hintmask_one_and_nine_hints(ctest_t *test) {
    const uint8_t one_hint[] = {149, 159, 18, 19, 0x80, 140, 140, 21, 149, 6, 14};
    CHECK_EQ_I64(test, shapes_run_glyph(one_hint, sizeof one_hint), 0);
    CHECK_EQ_U64(test, shapes_outline.count, 2u);
    shapes_check_move(test, 0u, 256, 256);
    shapes_check_line(test, 1u, 2816, 256);

    const uint8_t nine_hints[] = {
        140, 140, 140, 140, 140, 140, 140, 140, 140, 140, 18,
        140, 140, 140, 140, 140, 140, 140, 140, 19, 0xFF, 0x80,
        141, 141, 21, 149, 7, 14
    };
    CHECK_EQ_I64(test, shapes_run_glyph(nine_hints, sizeof nine_hints), 0);
    CHECK_EQ_U64(test, shapes_outline.count, 2u);
    shapes_check_move(test, 0u, 512, 512);
    shapes_check_line(test, 1u, 512, 3072);

    const uint8_t short_nine[] = {
        140, 140, 140, 140, 140, 140, 140, 140, 140, 140, 18,
        140, 140, 140, 140, 140, 140, 140, 140, 19, 0xFF
    };
    CHECK_EQ_I64(test, shapes_run_glyph(short_nine, sizeof short_nine), 5);
    CHECK_EQ_U64(test, shapes_outline.count, 0u);
    const uint8_t swallowed_end[] = {
        140, 140, 140, 140, 140, 140, 140, 140, 140, 140, 18,
        140, 140, 140, 140, 140, 140, 140, 140, 19, 0xFF, 14
    };
    CHECK_EQ_I64(test, shapes_run_glyph(swallowed_end, sizeof swallowed_end), 34);
    CHECK_EQ_U64(test, shapes_outline.count, 0u);
}

static void cff_test_hintmask_after_hstemhm_without_vstemhm(ctest_t *test) {
    const uint8_t direct[] = {140, 140, 18, 19, 0x80, 140, 141, 21, 14};
    CHECK_EQ_I64(test, shapes_run_glyph(direct, sizeof direct), 0);
    CHECK_EQ_U64(test, shapes_outline.count, 1u);
    shapes_check_move(test, 0u, 256, 512);

    const uint8_t implicit_vstem[] = {140, 140, 18, 141, 141, 19, 0xC0, 142, 143, 21, 14};
    CHECK_EQ_I64(test, shapes_run_glyph(implicit_vstem, sizeof implicit_vstem), 0);
    CHECK_EQ_U64(test, shapes_outline.count, 1u);
    shapes_check_move(test, 0u, 768, 1024);

    const uint8_t cntr_nine[] = {
        140, 140, 140, 140, 140, 140, 140, 140, 140, 140, 140, 140, 140, 140, 140, 140, 140, 140, 18,
        20, 0xAA, 0x80, 142, 142, 21, 14
    };
    CHECK_EQ_I64(test, shapes_run_glyph(cntr_nine, sizeof cntr_nine), 0);
    shapes_check_move(test, 0u, 768, 768);
}

static void cff_test_width_skipped_on_first_op(ctest_t *test) {
    const uint8_t w_hstem[] = {189, 140, 140, 1, 149, 159, 21, 14};
    CHECK_EQ_I64(test, shapes_run_glyph(w_hstem, sizeof w_hstem), 0);
    shapes_check_move(test, 0u, 2560, 5120);

    const uint8_t w_vmoveto[] = {189, 149, 4, 14};
    CHECK_EQ_I64(test, shapes_run_glyph(w_vmoveto, sizeof w_vmoveto), 0);
    shapes_check_move(test, 0u, 0, 2560);

    const uint8_t w_rmoveto[] = {189, 149, 159, 21, 14};
    CHECK_EQ_I64(test, shapes_run_glyph(w_rmoveto, sizeof w_rmoveto), 0);
    shapes_check_move(test, 0u, 2560, 5120);

    const uint8_t w_hmoveto[] = {189, 149, 22, 14};
    CHECK_EQ_I64(test, shapes_run_glyph(w_hmoveto, sizeof w_hmoveto), 0);
    shapes_check_move(test, 0u, 2560, 0);

    const uint8_t w_endchar[] = {189, 14};
    CHECK_EQ_I64(test, shapes_run_glyph(w_endchar, sizeof w_endchar), 1);

    const uint8_t second_width[] = {149, 4, 189, 149, 4, 14};
    CHECK_EQ_I64(test, shapes_run_glyph(second_width, sizeof second_width), 24);
    CHECK_EQ_U64(test, shapes_outline.count, 0u);
}

static void cff_test_fixed_rounding_once_half_away(ctest_t *test) {
    const uint8_t pos_prog[] = {
        255, 0, 0, 0, 127, 255, 0, 0, 0, 128, 21,
        255, 0, 0, 0, 128, 255, 0, 0, 0, 128, 5,
        14
    };
    CHECK_EQ_I64(test, shapes_run_glyph(pos_prog, sizeof pos_prog), 0);
    CHECK_EQ_U64(test, shapes_outline.count, 2u);
    shapes_check_move(test, 0u, 0, 1);
    shapes_check_line(test, 1u, 1, 1);

    const uint8_t neg_prog[] = {
        255, 0xFF, 0xFF, 0xFF, 0x81, 255, 0xFF, 0xFF, 0xFF, 0x80, 21,
        255, 0xFF, 0xFF, 0xFF, 0x80, 255, 0xFF, 0xFF, 0xFF, 0x80, 5,
        14
    };
    CHECK_EQ_I64(test, shapes_run_glyph(neg_prog, sizeof neg_prog), 0);
    CHECK_EQ_U64(test, shapes_outline.count, 2u);
    shapes_check_move(test, 0u, 0, -1);
    shapes_check_line(test, 1u, -1, -1);
}

static void cff_test_hflex_extreme_dy_no_overflow(ctest_t *test) {
    const uint8_t prog[] = {
        139, 139, 21,
        140, 140, 255, 0x80, 0, 0, 0, 140, 140, 140, 140, 12, 34,
        14
    };
    CHECK_EQ_I64(test, shapes_run_glyph(prog, sizeof prog), 0);
    CHECK_EQ_U64(test, shapes_outline.count, 3u);
    const int32_t first[6] = {256, 0, 512, -8388608, 768, -8388608};
    const int32_t second[6] = {1024, -8388608, 1280, 0, 1536, 0};
    shapes_check_curve(test, 1u, first);
    shapes_check_curve(test, 2u, second);
}

CTEST_SUITE("cff_shapes",
    {"box_and_linetos", cff_test_box_and_linetos},
    {"alternating_linetos", cff_test_alternating_linetos},
    {"empty_glyph_space", cff_test_empty_glyph_space},
    {"rrcurveto_rcurveline_rlinecurve", cff_test_rrcurveto_rcurveline_rlinecurve},
    {"vvcurveto_and_hhcurveto", cff_test_vvcurveto_and_hhcurveto},
    {"vhcurveto_four_five_eight_nine", cff_test_vhcurveto_four_five_eight_nine},
    {"hvcurveto_four_five_eight_nine", cff_test_hvcurveto_four_five_eight_nine},
    {"flex_forms", cff_test_flex_forms},
    {"flex1_branches", cff_test_flex1_branches},
    {"nested_global_and_local_subrs", cff_test_nested_global_and_local_subrs},
    {"hintmask_one_and_nine_hints", cff_test_hintmask_one_and_nine_hints},
    {"hintmask_after_hstemhm_without_vstemhm", cff_test_hintmask_after_hstemhm_without_vstemhm},
    {"width_skipped_on_first_op", cff_test_width_skipped_on_first_op},
    {"fixed_rounding_once_half_away", cff_test_fixed_rounding_once_half_away},
    {"hflex_extreme_dy_no_overflow", cff_test_hflex_extreme_dy_no_overflow})
