#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/draw/ink/ink.h"
#include "lib/fmt/sha256/sha256.h"

enum {
    INK_CURVE_CELLS_CAP = 256 * 256,
    INK_CURVE_ROW_CAP = 256,
    INK_CIRCLE_CENTER = 110 * 256,
    INK_CIRCLE_RADIUS = 100 * 256,
    INK_CIRCLE_HANDLE = 14138
};

typedef struct ink_curve_capture {
    uint8_t pixels[INK_CURVE_CELLS_CAP];
    uint32_t width;
    uint32_t height;
    uint64_t sum;
} ink_curve_capture;

static ink_cell ink_curve_cells[INK_CURVE_CELLS_CAP];
static uint8_t ink_curve_row_buf[INK_CURVE_ROW_CAP];
static ink_curve_capture ink_curve_first;
static ink_curve_capture ink_curve_second;

static bool ink_test_curve_emit(void *context, uint32_t row, const uint8_t *coverage, size_t width) {
    ink_curve_capture *capture = context;
    memcpy(capture->pixels + (size_t)row * width, coverage, width);
    for (size_t col = 0u; col < width; col++) {
        capture->sum = capture->sum + (uint64_t)coverage[col];
    }
    return true;
}

static ink_sink ink_test_curve_sink(ink_curve_capture *capture, uint32_t width, uint32_t height) {
    memset(capture, 0, sizeof *capture);
    capture->width = width;
    capture->height = height;
    ink_sink sink = {ink_test_curve_emit, capture, ink_curve_row_buf, sizeof ink_curve_row_buf};
    return sink;
}

static void ink_test_draw_circle(ctest_t *test, ink_work *work) {
    int32_t ctr = INK_CIRCLE_CENTER;
    int32_t rad = INK_CIRCLE_RADIUS;
    int32_t hnd = INK_CIRCLE_HANDLE;
    CHECK_EQ_I64(test, ink_move(work, (ink_point){ctr + rad, ctr}), 0);
    CHECK_EQ_I64(test, ink_cubic(work, (ink_point){ctr + rad, ctr + hnd},
        (ink_point){ctr + hnd, ctr + rad}, (ink_point){ctr, ctr + rad}), 0);
    CHECK_EQ_I64(test, ink_cubic(work, (ink_point){ctr - hnd, ctr + rad},
        (ink_point){ctr - rad, ctr + hnd}, (ink_point){ctr - rad, ctr}), 0);
    CHECK_EQ_I64(test, ink_cubic(work, (ink_point){ctr - rad, ctr - hnd},
        (ink_point){ctr - hnd, ctr - rad}, (ink_point){ctr, ctr - rad}), 0);
    CHECK_EQ_I64(test, ink_cubic(work, (ink_point){ctr + hnd, ctr - rad},
        (ink_point){ctr + rad, ctr - hnd}, (ink_point){ctr + rad, ctr}), 0);
}

static void ink_test_circle_radius_100_area(ctest_t *test) {
    ink_box box = {0, 0, 220, 220};
    ink_work work;
    ink_sink sink = ink_test_curve_sink(&ink_curve_first, 220, 220);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_curve_cells, INK_CURVE_CELLS_CAP), 0);
    ink_test_draw_circle(test, &work);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    uint64_t expected_scaled = 314159265ull * 255ull;
    uint64_t actual_scaled = ink_curve_first.sum * 10000ull;
    uint64_t diff = actual_scaled > expected_scaled
                        ? actual_scaled - expected_scaled
                        : expected_scaled - actual_scaled;
    CHECK(test, diff * 1000ull <= expected_scaled);
    CHECK(test, ink_curve_first.pixels[110u * 220u + 110u] == 255u);
    CHECK(test, ink_curve_first.pixels[0] == 0u);
}

static void ink_test_draw_fixed_curved_shape(ctest_t *test, ink_work *work, bool reverse) {
    if (!reverse) {
        CHECK_EQ_I64(test, ink_move(work, (ink_point){512, 1024}), 0);
        CHECK_EQ_I64(test, ink_quad(work, (ink_point){4096, 256}, (ink_point){7680, 1536}), 0);
        CHECK_EQ_I64(test, ink_cubic(work, (ink_point){7936, 4096},
            (ink_point){6144, 7168}, (ink_point){4096, 7680}), 0);
        CHECK_EQ_I64(test, ink_cubic(work, (ink_point){1536, 7424},
            (ink_point){256, 4608}, (ink_point){512, 1024}), 0);
        return;
    }
    CHECK_EQ_I64(test, ink_move(work, (ink_point){512, 1024}), 0);
    CHECK_EQ_I64(test, ink_cubic(work, (ink_point){256, 4608},
        (ink_point){1536, 7424}, (ink_point){4096, 7680}), 0);
    CHECK_EQ_I64(test, ink_cubic(work, (ink_point){6144, 7168},
        (ink_point){7936, 4096}, (ink_point){7680, 1536}), 0);
    CHECK_EQ_I64(test, ink_quad(work, (ink_point){4096, 256}, (ink_point){512, 1024}), 0);
}

static void ink_test_pinned_curved_shape_sha256(ctest_t *test) {
    static const uint8_t expected[SHA256_BYTES] = {
        0xb5, 0x34, 0xd2, 0xe4, 0xd1, 0x19, 0x6b, 0x7f,
        0x0a, 0x1c, 0x14, 0xcf, 0xc3, 0x68, 0x0c, 0x9f,
        0x7d, 0x3d, 0x40, 0xce, 0x22, 0xa9, 0x9b, 0x11,
        0xd5, 0x62, 0xc2, 0xac, 0x1d, 0x77, 0xde, 0x3f
    };
    ink_box box = {0, 0, 32, 32};
    ink_work work;
    ink_sink sink = ink_test_curve_sink(&ink_curve_first, 32, 32);
    uint8_t digest[SHA256_BYTES];
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_curve_cells, INK_CURVE_CELLS_CAP), 0);
    ink_test_draw_fixed_curved_shape(test, &work, false);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK(test, ink_curve_first.sum > 20000u);
    CHECK_EQ_U64(test, ink_curve_first.pixels[16u * 32u + 16u], 255);
    CHECK_EQ_U64(test, ink_curve_first.pixels[0], 0);
    CHECK(test, sha256_of(ink_curve_first.pixels, 1024, digest));
    CHECK_EQ_MEM(test, digest, SHA256_BYTES, expected, SHA256_BYTES);
}

static void ink_test_curve_endpoints_swapped_matches(ctest_t *test) {
    ink_box box = {0, 0, 32, 32};
    ink_work work;
    ink_sink sink_fwd = ink_test_curve_sink(&ink_curve_first, 32, 32);
    ink_sink sink_rev = ink_test_curve_sink(&ink_curve_second, 32, 32);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_curve_cells, INK_CURVE_CELLS_CAP), 0);
    ink_test_draw_fixed_curved_shape(test, &work, false);
    CHECK_EQ_I64(test, ink_end(&work, &sink_fwd), 0);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_curve_cells, INK_CURVE_CELLS_CAP), 0);
    ink_test_draw_fixed_curved_shape(test, &work, true);
    CHECK_EQ_I64(test, ink_end(&work, &sink_rev), 0);
    CHECK_EQ_MEM(test, ink_curve_first.pixels, 1024, ink_curve_second.pixels, 1024);
}

static void ink_test_curve_control_points_far_outside(ctest_t *test) {
    ink_box box = {0, 0, 16, 16};
    ink_work work;
    ink_sink sink_fwd = ink_test_curve_sink(&ink_curve_first, 16, 16);
    ink_sink sink_rev = ink_test_curve_sink(&ink_curve_second, 16, 16);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_curve_cells, INK_CURVE_CELLS_CAP), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){-4194304, -4194304}), 0);
    CHECK_EQ_I64(test, ink_cubic(&work, (ink_point){4194304, -4194304},
        (ink_point){-4194304, 4194304}, (ink_point){4194304, 4194304}), 0);
    CHECK_EQ_I64(test, ink_quad(&work, (ink_point){-4194304, 4194304}, (ink_point){-4194304, -4194304}), 0);
    CHECK_EQ_I64(test, ink_end(&work, &sink_fwd), 0);
    CHECK_EQ_U64(test, work.line_count, 128);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_curve_cells, INK_CURVE_CELLS_CAP), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){-4194304, -4194304}), 0);
    CHECK_EQ_I64(test, ink_quad(&work, (ink_point){-4194304, 4194304}, (ink_point){4194304, 4194304}), 0);
    CHECK_EQ_I64(test, ink_cubic(&work, (ink_point){-4194304, 4194304},
        (ink_point){4194304, -4194304}, (ink_point){-4194304, -4194304}), 0);
    CHECK_EQ_I64(test, ink_end(&work, &sink_rev), 0);
    CHECK_EQ_MEM(test, ink_curve_first.pixels, 256, ink_curve_second.pixels, 256);
}

static void ink_test_quad_and_cubic_whole_pixel_shift(ctest_t *test) {
    ink_box box_first = {0, 0, 32, 32};
    ink_box box_second = {-100, 50, 32, 32};
    int32_t shift_x = -100 * 256;
    int32_t shift_y = 50 * 256;
    ink_work work;
    ink_sink sink_fwd = ink_test_curve_sink(&ink_curve_first, 32, 32);
    ink_sink sink_shf = ink_test_curve_sink(&ink_curve_second, 32, 32);
    CHECK_EQ_I64(test, ink_begin(&work, &box_first, ink_curve_cells, INK_CURVE_CELLS_CAP), 0);
    ink_test_draw_fixed_curved_shape(test, &work, false);
    CHECK_EQ_I64(test, ink_end(&work, &sink_fwd), 0);
    CHECK_EQ_I64(test, ink_begin(&work, &box_second, ink_curve_cells, INK_CURVE_CELLS_CAP), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){512 + shift_x, 1024 + shift_y}), 0);
    CHECK_EQ_I64(test, ink_quad(&work, (ink_point){4096 + shift_x, 256 + shift_y},
        (ink_point){7680 + shift_x, 1536 + shift_y}), 0);
    CHECK_EQ_I64(test, ink_cubic(&work, (ink_point){7936 + shift_x, 4096 + shift_y},
        (ink_point){6144 + shift_x, 7168 + shift_y}, (ink_point){4096 + shift_x, 7680 + shift_y}), 0);
    CHECK_EQ_I64(test, ink_cubic(&work, (ink_point){1536 + shift_x, 7424 + shift_y},
        (ink_point){256 + shift_x, 4608 + shift_y}, (ink_point){512 + shift_x, 1024 + shift_y}), 0);
    CHECK_EQ_I64(test, ink_end(&work, &sink_shf), 0);
    CHECK_EQ_MEM(test, ink_curve_first.pixels, 1024, ink_curve_second.pixels, 1024);
}

static void ink_test_degenerate_curves_use_one_step(ctest_t *test) {
    ink_box box = {0, 0, 4, 4};
    ink_work work;
    ink_sink sink = ink_test_curve_sink(&ink_curve_first, 4, 4);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_curve_cells, INK_CURVE_CELLS_CAP), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){256, 256}), 0);
    CHECK_EQ_I64(test, ink_quad(&work, (ink_point){256, 256}, (ink_point){256, 256}), 0);
    CHECK_EQ_I64(test, ink_cubic(&work, (ink_point){256, 256}, (ink_point){256, 256}, (ink_point){256, 256}), 0);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_U64(test, work.line_count, 2);
    CHECK_EQ_U64(test, ink_curve_first.sum, 0);
}

static void ink_test_quad_flatness_under_sixteenth(ctest_t *test) {
    ink_box box = {0, 0, 20, 22};
    ink_work work;
    ink_sink sink = ink_test_curve_sink(&ink_curve_first, 20, 22);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_curve_cells, INK_CURVE_CELLS_CAP), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){0, 0}), 0);
    CHECK_EQ_I64(test, ink_quad(&work, (ink_point){2560, 10000}, (ink_point){5120, 0}), 0);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_U64(test, work.line_count, 22);
    uint8_t apex = ink_curve_first.pixels[19u * 20u + 10u];
    CHECK(test, apex >= 103u && apex <= 119u);
    CHECK_EQ_U64(test, ink_curve_first.pixels[18u * 20u + 10u], 255);
    CHECK_EQ_U64(test, ink_curve_first.pixels[20u * 20u + 10u], 0);
}

static void ink_test_cubic_flatness_under_sixteenth(ctest_t *test) {
    ink_box box = {0, 0, 40, 32};
    ink_work work;
    ink_sink sink = ink_test_curve_sink(&ink_curve_first, 40, 32);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_curve_cells, INK_CURVE_CELLS_CAP), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){0, 0}), 0);
    CHECK_EQ_I64(test, ink_cubic(&work, (ink_point){0, 10000}, (ink_point){10240, 10000}, (ink_point){10240, 0}), 0);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_U64(test, work.line_count, 31);
    uint8_t apex = ink_curve_first.pixels[29u * 40u + 20u];
    CHECK(test, apex >= 57u && apex <= 73u);
    CHECK_EQ_U64(test, ink_curve_first.pixels[28u * 40u + 20u], 255);
    CHECK_EQ_U64(test, ink_curve_first.pixels[30u * 40u + 20u], 0);
}

CTEST_SUITE("ink_curve",
    {"circle_radius_100_area", ink_test_circle_radius_100_area},
    {"pinned_curved_shape_sha256", ink_test_pinned_curved_shape_sha256},
    {"curve_endpoints_swapped_matches", ink_test_curve_endpoints_swapped_matches},
    {"curve_control_points_far_outside", ink_test_curve_control_points_far_outside},
    {"quad_and_cubic_whole_pixel_shift", ink_test_quad_and_cubic_whole_pixel_shift},
    {"degenerate_curves_use_one_step", ink_test_degenerate_curves_use_one_step},
    {"quad_flatness_under_sixteenth", ink_test_quad_flatness_under_sixteenth},
    {"cubic_flatness_under_sixteenth", ink_test_cubic_flatness_under_sixteenth})
