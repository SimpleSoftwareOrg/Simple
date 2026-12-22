#include <string.h>

#include "ctest/ctest.h"
#include "lib/draw/ink/ink.h"

static ink_cell ink_moved_cells[256];
static uint8_t ink_moved_row[16];
static uint8_t ink_moved_picture[256];
static uint8_t ink_moved_first[256];
static uint32_t ink_moved_seed;

static bool ink_moved_emit(void *context, uint32_t row, const uint8_t *coverage, size_t width) {
    uint8_t *picture = context;
    memcpy(picture + (size_t)row * width, coverage, width);
    return true;
}

static int32_t ink_moved_next(uint32_t span) {
    ink_moved_seed = ink_moved_seed * 1664525u + 1013904223u;
    return (int32_t)((ink_moved_seed >> 8) % span);
}

static void ink_moved_points(ink_point points[3]) {
    for (uint32_t index = 0u; index < 3u; index++) {
        points[index].pos_x = ink_moved_next(3072u) - 512;
        points[index].pos_y = ink_moved_next(3072u) - 512;
    }
}

static void ink_moved_finish(ctest_t *test, ink_work *work) {
    ink_sink sink = {ink_moved_emit, ink_moved_picture, ink_moved_row, sizeof ink_moved_row};
    memset(ink_moved_picture, 0, sizeof ink_moved_picture);
    CHECK_EQ_I64(test, ink_end(work, &sink), 0);
}

static void ink_moved_draw_quad(ctest_t *test, const ink_point points[3], int32_t pixels) {
    ink_box box = {pixels, pixels, 8u, 8u};
    ink_work work;
    int32_t shift = pixels * 256;
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_moved_cells, 256u), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){points[0].pos_x + shift,
        points[0].pos_y + shift}), 0);
    CHECK_EQ_I64(test, ink_quad(&work,
        (ink_point){points[1].pos_x + shift, points[1].pos_y + shift},
        (ink_point){points[2].pos_x + shift, points[2].pos_y + shift}), 0);
    ink_moved_finish(test, &work);
}

static void ink_moved_curve_across_zero(ctest_t *test) {
    ink_point points[3];
    ink_moved_seed = 1u;
    for (uint32_t round = 0u; round < 200u; round++) {
        ink_moved_points(points);
        ink_moved_draw_quad(test, points, -20);
        memcpy(ink_moved_first, ink_moved_picture, 64u);
        ink_moved_draw_quad(test, points, 20);
        CHECK_EQ_MEM(test, ink_moved_picture, 64u, ink_moved_first, 64u);
    }
}

static void ink_moved_draw_triangle(ctest_t *test, const ink_point points[3], ink_box box) {
    ink_work work;
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_moved_cells, 256u), 0);
    CHECK_EQ_I64(test, ink_move(&work, points[0]), 0);
    CHECK_EQ_I64(test, ink_line(&work, points[1]), 0);
    CHECK_EQ_I64(test, ink_line(&work, points[2]), 0);
    ink_moved_finish(test, &work);
}

static void ink_moved_cut_box_matches_whole(ctest_t *test) {
    ink_point points[3];
    ink_moved_seed = 2u;
    for (uint32_t round = 0u; round < 200u; round++) {
        ink_moved_points(points);
        ink_moved_draw_triangle(test, points, (ink_box){0, 0, 8u, 8u});
        memcpy(ink_moved_first, ink_moved_picture, 64u);
        ink_moved_draw_triangle(test, points, (ink_box){2, 1, 3u, 5u});
        for (uint32_t row = 0u; row < 5u; row++) {
            CHECK_EQ_MEM(test, ink_moved_picture + row * 3u, 3u,
                         ink_moved_first + (row + 1u) * 8u + 2u, 3u);
        }
    }
}

CTEST_SUITE("ink_moved",
    {"curve_across_zero", ink_moved_curve_across_zero},
    {"cut_box_matches_whole", ink_moved_cut_box_matches_whole}
)
