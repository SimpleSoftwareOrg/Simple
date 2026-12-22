#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/draw/ink/ink.h"

enum {
    INK_SHAPE_BUF_CAP = 4096,
    INK_SHAPE_ROW_CAP = 128
};

typedef struct ink_shape_capture {
    uint8_t pixels[INK_SHAPE_BUF_CAP];
    uint32_t width;
    uint32_t height;
    uint32_t rows_seen;
    bool order_ok;
} ink_shape_capture;

static ink_cell ink_shape_cells[INK_SHAPE_BUF_CAP];
static uint8_t ink_shape_row_buf[INK_SHAPE_ROW_CAP];
static ink_shape_capture ink_shape_cap;

static bool ink_test_shape_emit(void *context, uint32_t row, const uint8_t *coverage, size_t width) {
    ink_shape_capture *capture = context;
    if (row != capture->rows_seen || width != (size_t)capture->width || row >= capture->height) {
        capture->order_ok = false;
        return false;
    }
    memcpy(capture->pixels + (size_t)row * width, coverage, width);
    capture->rows_seen = capture->rows_seen + 1u;
    return true;
}

static ink_sink ink_test_shape_sink(ink_shape_capture *capture, uint32_t width, uint32_t height) {
    memset(capture, 0, sizeof *capture);
    capture->width = width;
    capture->height = height;
    capture->order_ok = true;
    ink_sink sink = {ink_test_shape_emit, capture, ink_shape_row_buf, sizeof ink_shape_row_buf};
    return sink;
}

static void ink_test_add_rect(ctest_t *test, ink_work *work, const ink_box *rect, bool clockwise) {
    int32_t left = rect->left;
    int32_t top = rect->top;
    int32_t right = left + (int32_t)rect->width;
    int32_t bottom = top + (int32_t)rect->height;
    CHECK_EQ_I64(test, ink_move(work, (ink_point){left, top}), 0);
    if (clockwise) {
        CHECK_EQ_I64(test, ink_line(work, (ink_point){right, top}), 0);
        CHECK_EQ_I64(test, ink_line(work, (ink_point){right, bottom}), 0);
        CHECK_EQ_I64(test, ink_line(work, (ink_point){left, bottom}), 0);
    } else {
        CHECK_EQ_I64(test, ink_line(work, (ink_point){left, bottom}), 0);
        CHECK_EQ_I64(test, ink_line(work, (ink_point){right, bottom}), 0);
        CHECK_EQ_I64(test, ink_line(work, (ink_point){right, top}), 0);
    }
}

static void ink_test_box_on_pixel_edges(ctest_t *test) {
    static const uint8_t expected[16] = {
        0, 0, 0, 0,
        0, 255, 255, 0,
        0, 255, 255, 0,
        0, 0, 0, 0
    };
    ink_box box = {0, 0, 4, 4};
    ink_box rect = {256, 256, 512, 512};
    ink_work work;
    ink_sink sink = ink_test_shape_sink(&ink_shape_cap, 4, 4);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_shape_cells, INK_SHAPE_BUF_CAP), 0);
    ink_test_add_rect(test, &work, &rect, true);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK(test, ink_shape_cap.order_ok);
    CHECK_EQ_U64(test, ink_shape_cap.rows_seen, 4);
    CHECK_EQ_MEM(test, ink_shape_cap.pixels, 16, expected, 16);
}

static void ink_test_box_shifted_half_pixel(ctest_t *test) {
    static const uint8_t expected[12] = {
        128, 255, 128,
        128, 255, 128,
        0, 0, 0,
        0, 0, 0
    };
    ink_box box = {0, 0, 3, 4};
    ink_box rect = {128, 0, 512, 512};
    ink_work work;
    ink_sink sink = ink_test_shape_sink(&ink_shape_cap, 3, 4);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_shape_cells, INK_SHAPE_BUF_CAP), 0);
    ink_test_add_rect(test, &work, &rect, true);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_MEM(test, ink_shape_cap.pixels, 12, expected, 12);
}

static void ink_test_box_shifted_quarter_pixel(ctest_t *test) {
    static const uint8_t expected[9] = {
        191, 255, 64,
        191, 255, 64,
        0, 0, 0
    };
    ink_box box = {0, 0, 3, 3};
    ink_box rect = {64, 0, 512, 512};
    ink_work work;
    ink_sink sink = ink_test_shape_sink(&ink_shape_cap, 3, 3);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_shape_cells, INK_SHAPE_BUF_CAP), 0);
    ink_test_add_rect(test, &work, &rect, true);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_MEM(test, ink_shape_cap.pixels, 9, expected, 9);
}

static void ink_test_box_shifted_one_subpixel(ctest_t *test) {
    static const uint8_t expected[9] = {
        254, 255, 1,
        254, 255, 1,
        0, 0, 0
    };
    ink_box box = {0, 0, 3, 3};
    ink_box rect = {1, 0, 512, 512};
    ink_work work;
    ink_sink sink = ink_test_shape_sink(&ink_shape_cap, 3, 3);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_shape_cells, INK_SHAPE_BUF_CAP), 0);
    ink_test_add_rect(test, &work, &rect, true);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_MEM(test, ink_shape_cap.pixels, 9, expected, 9);
}

static void ink_test_triangle_exact(ctest_t *test) {
    static const uint8_t expected[4] = {128, 0, 255, 128};
    ink_box box = {0, 0, 2, 2};
    ink_work work;
    ink_sink sink = ink_test_shape_sink(&ink_shape_cap, 2, 2);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_shape_cells, INK_SHAPE_BUF_CAP), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){0, 0}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){512, 512}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){0, 512}), 0);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_MEM(test, ink_shape_cap.pixels, 4, expected, 4);
}

static void ink_test_box_with_hole_opposite_dir(ctest_t *test) {
    static const uint8_t expected[16] = {
        255, 255, 255, 255,
        255, 0, 0, 255,
        255, 0, 0, 255,
        255, 255, 255, 255
    };
    ink_box box = {0, 0, 4, 4};
    ink_box outer = {0, 0, 1024, 1024};
    ink_box inner = {256, 256, 512, 512};
    ink_work work;
    ink_sink sink = ink_test_shape_sink(&ink_shape_cap, 4, 4);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_shape_cells, INK_SHAPE_BUF_CAP), 0);
    ink_test_add_rect(test, &work, &outer, true);
    ink_test_add_rect(test, &work, &inner, false);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_MEM(test, ink_shape_cap.pixels, 16, expected, 16);
}

static void ink_test_same_box_twice_same_direction(ctest_t *test) {
    static const uint8_t expected[16] = {
        0, 0, 0, 0,
        0, 255, 255, 0,
        0, 255, 255, 0,
        0, 0, 0, 0
    };
    ink_box box = {0, 0, 4, 4};
    ink_box outer = {256, 256, 512, 512};
    ink_work work;
    ink_sink sink = ink_test_shape_sink(&ink_shape_cap, 4, 4);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_shape_cells, INK_SHAPE_BUF_CAP), 0);
    ink_test_add_rect(test, &work, &outer, true);
    ink_test_add_rect(test, &work, &outer, true);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_MEM(test, ink_shape_cap.pixels, 16, expected, 16);
}

static void ink_test_cut_left_counts_for_running_sum(ctest_t *test) {
    static const uint8_t expected[9] = {
        255, 255, 0,
        255, 255, 0,
        255, 255, 0
    };
    ink_box box = {0, 0, 3, 3};
    ink_box rect = {-512, 0, 1024, 768};
    ink_work work;
    ink_sink sink = ink_test_shape_sink(&ink_shape_cap, 3, 3);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_shape_cells, INK_SHAPE_BUF_CAP), 0);
    ink_test_add_rect(test, &work, &rect, true);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_MEM(test, ink_shape_cap.pixels, 9, expected, 9);
}

static void ink_test_cut_right_above_below(ctest_t *test) {
    static const uint8_t expected[9] = {
        0, 255, 255,
        0, 255, 255,
        0, 255, 255
    };
    ink_box box = {0, 0, 3, 3};
    ink_box rect = {256, -512, 1280, 1792};
    ink_work work;
    ink_sink sink = ink_test_shape_sink(&ink_shape_cap, 3, 3);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_shape_cells, INK_SHAPE_BUF_CAP), 0);
    ink_test_add_rect(test, &work, &rect, true);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_MEM(test, ink_shape_cap.pixels, 9, expected, 9);
}

static void ink_test_cut_each_side_diagonal(ctest_t *test) {
    static const uint8_t expected[9] = {
        255, 255, 255,
        255, 255, 255,
        255, 255, 255
    };
    ink_box box = {2, 3, 3, 3};
    ink_box rect = {-512, -256, 4096, 4096};
    ink_work work;
    ink_sink sink = ink_test_shape_sink(&ink_shape_cap, 3, 3);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_shape_cells, INK_SHAPE_BUF_CAP), 0);
    ink_test_add_rect(test, &work, &rect, false);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_MEM(test, ink_shape_cap.pixels, 9, expected, 9);
}

static void ink_test_cut_diagonal_all_sides(ctest_t *test) {
    static const uint8_t expected[4] = {255, 255, 255, 128};
    ink_box box = {0, 0, 2, 2};
    ink_work work;
    ink_sink sink = ink_test_shape_sink(&ink_shape_cap, 2, 2);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_shape_cells, INK_SHAPE_BUF_CAP), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){-256, -256}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){768, -256}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){768, 0}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){0, 768}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){-256, 768}), 0);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_MEM(test, ink_shape_cap.pixels, 4, expected, 4);
}

static void ink_test_cut_right_diagonal_in_row(ctest_t *test) {
    static const uint8_t expected[4] = {255, 191, 255, 191};
    ink_box box = {0, 0, 2, 2};
    ink_work work;
    ink_sink sink = ink_test_shape_sink(&ink_shape_cap, 2, 2);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_shape_cells, INK_SHAPE_BUF_CAP), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){-256, 0}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){768, 0}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){256, 256}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){768, 512}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){-256, 512}), 0);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_MEM(test, ink_shape_cap.pixels, 4, expected, 4);
}

static void ink_test_whole_pixel_shift_moves_bytes_unchanged(ctest_t *test) {
    static ink_shape_capture first;
    static ink_shape_capture second;
    ink_box box_first = {0, 0, 12, 10};
    ink_box box_second = {7, -5, 12, 10};
    ink_work work;
    ink_sink sink_first = ink_test_shape_sink(&first, 12, 10);
    ink_sink sink_second = ink_test_shape_sink(&second, 12, 10);
    CHECK_EQ_I64(test, ink_begin(&work, &box_first, ink_shape_cells, INK_SHAPE_BUF_CAP), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){300, 200}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){2400, 900}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){1100, 2100}), 0);
    CHECK_EQ_I64(test, ink_end(&work, &sink_first), 0);
    CHECK_EQ_I64(test, ink_begin(&work, &box_second, ink_shape_cells, INK_SHAPE_BUF_CAP), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){300 + 7 * 256, 200 - 5 * 256}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){2400 + 7 * 256, 900 - 5 * 256}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){1100 + 7 * 256, 2100 - 5 * 256}), 0);
    CHECK_EQ_I64(test, ink_end(&work, &sink_second), 0);
    CHECK_EQ_MEM(test, first.pixels, 120, second.pixels, 120);
}

static void ink_test_move_closes_open_contour(ctest_t *test) {
    static const uint8_t expected[16] = {
        255, 0, 0, 0,
        255, 0, 0, 255,
        255, 0, 0, 255,
        0, 0, 0, 0
    };
    ink_box box = {0, 0, 4, 4};
    ink_work work;
    ink_sink sink = ink_test_shape_sink(&ink_shape_cap, 4, 4);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_shape_cells, INK_SHAPE_BUF_CAP), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){0, 0}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){256, 0}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){256, 768}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){0, 768}), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){768, 256}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){1024, 256}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){1024, 768}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){768, 768}), 0);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_MEM(test, ink_shape_cap.pixels, 16, expected, 16);
}

static void ink_test_empty_shape_outputs_zeros(ctest_t *test) {
    static const uint8_t expected[6] = {0, 0, 0, 0, 0, 0};
    ink_box box = {0, 0, 3, 2};
    ink_work work;
    ink_sink sink = ink_test_shape_sink(&ink_shape_cap, 3, 2);
    memset(ink_shape_cap.pixels, 0xFF, 6);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_shape_cells, INK_SHAPE_BUF_CAP), 0);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_MEM(test, ink_shape_cap.pixels, 6, expected, 6);
}

static void ink_test_single_move_without_lines_is_empty(ctest_t *test) {
    static const uint8_t expected[6] = {0, 0, 0, 0, 0, 0};
    ink_box box = {0, 0, 3, 2};
    ink_work work;
    ink_sink sink = ink_test_shape_sink(&ink_shape_cap, 3, 2);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_shape_cells, INK_SHAPE_BUF_CAP), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){100, 100}), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){200, 200}), 0);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_U64(test, work.line_count, 0);
    CHECK_EQ_MEM(test, ink_shape_cap.pixels, 6, expected, 6);
}

static void ink_test_reversed_line_triangle_matches(ctest_t *test) {
    static ink_shape_capture forward;
    static ink_shape_capture backward;
    ink_box box = {0, 0, 8, 8};
    ink_work work;
    ink_sink sink_fwd = ink_test_shape_sink(&forward, 8, 8);
    ink_sink sink_bwd = ink_test_shape_sink(&backward, 8, 8);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_shape_cells, INK_SHAPE_BUF_CAP), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){37, 19}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){1900, 513}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){641, 1899}), 0);
    CHECK_EQ_I64(test, ink_end(&work, &sink_fwd), 0);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_shape_cells, INK_SHAPE_BUF_CAP), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){37, 19}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){641, 1899}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){1900, 513}), 0);
    CHECK_EQ_I64(test, ink_end(&work, &sink_bwd), 0);
    CHECK_EQ_MEM(test, forward.pixels, 64, backward.pixels, 64);
}

CTEST_SUITE("ink_shapes",
    {"box_on_pixel_edges", ink_test_box_on_pixel_edges},
    {"box_shifted_half_pixel", ink_test_box_shifted_half_pixel},
    {"box_shifted_quarter_pixel", ink_test_box_shifted_quarter_pixel},
    {"box_shifted_one_subpixel", ink_test_box_shifted_one_subpixel},
    {"triangle_exact", ink_test_triangle_exact},
    {"box_with_hole_opposite_dir", ink_test_box_with_hole_opposite_dir},
    {"same_box_twice_same_direction", ink_test_same_box_twice_same_direction},
    {"cut_left_counts_for_running_sum", ink_test_cut_left_counts_for_running_sum},
    {"cut_right_above_below", ink_test_cut_right_above_below},
    {"cut_each_side_diagonal", ink_test_cut_each_side_diagonal},
    {"cut_diagonal_all_sides", ink_test_cut_diagonal_all_sides},
    {"cut_right_diagonal_in_row", ink_test_cut_right_diagonal_in_row},
    {"whole_pixel_shift_moves_bytes_unchanged", ink_test_whole_pixel_shift_moves_bytes_unchanged},
    {"move_closes_open_contour", ink_test_move_closes_open_contour},
    {"empty_shape_outputs_zeros", ink_test_empty_shape_outputs_zeros},
    {"single_move_without_lines_is_empty", ink_test_single_move_without_lines_is_empty},
    {"reversed_line_triangle_matches", ink_test_reversed_line_triangle_matches})
