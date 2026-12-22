#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/draw/ink/ink.h"

enum {
    INK_LIMIT_ROW_CAP = 2778
};

typedef struct ink_limit_sink_state {
    uint32_t rows_seen;
    uint32_t fail_at;
    bool has_fail;
    uint8_t last_first;
    uint8_t first_row_buf[16];
} ink_limit_sink_state;

static ink_cell ink_limit_cells[INK_CELLS_MAX];
static uint8_t ink_limit_row_buf[INK_LIMIT_ROW_CAP];

static bool ink_test_limit_emit(void *context, uint32_t row, const uint8_t *coverage, size_t width) {
    ink_limit_sink_state *state = context;
    if (state->has_fail && row == state->fail_at) {
        return false;
    }
    state->rows_seen = state->rows_seen + 1u;
    if (width > 0u) {
        state->last_first = coverage[0];
    }
    if (row == 0u && width <= sizeof state->first_row_buf) {
        memcpy(state->first_row_buf, coverage, width);
    }
    return true;
}

static ink_sink ink_test_limit_sink(ink_limit_sink_state *state) {
    memset(state, 0, sizeof *state);
    ink_sink sink = {ink_test_limit_emit, state, ink_limit_row_buf, sizeof ink_limit_row_buf};
    return sink;
}

static void ink_test_limits_and_codes_pinned(ctest_t *test) {
    CHECK_EQ_I64(test, INK_SUBPIX, 256);
    CHECK_EQ_I64(test, INK_COORD_MIN, -4194304);
    CHECK_EQ_I64(test, INK_COORD_MAX, 4194304);
    CHECK_EQ_I64(test, INK_BOX_COORD_MIN, -16384);
    CHECK_EQ_I64(test, INK_BOX_COORD_MAX, 16384);
    CHECK_EQ_I64(test, INK_WIDTH_MAX, 2778);
    CHECK_EQ_I64(test, INK_HEIGHT_MAX, 1920);
    CHECK_EQ_I64(test, INK_CELLS_MAX, 1048576);
    CHECK_EQ_I64(test, INK_LINES_MAX, 65536);
    CHECK_EQ_I64(test, INK_CURVE_STEPS_MAX, 64);
    CHECK_EQ_I64(test, INK_COVER_ABS_MAX, 16777216);
    CHECK_EQ_I64(test, INK_REM_BASE, 512);
    CHECK_EQ_I64(test, INK_OK, 0);
    CHECK_EQ_I64(test, INK_REFUSED_NULL, 1);
    CHECK_EQ_I64(test, INK_REFUSED_BOX, 2);
    CHECK_EQ_I64(test, INK_REFUSED_CAPACITY, 3);
    CHECK_EQ_I64(test, INK_REFUSED_COORD, 4);
    CHECK_EQ_I64(test, INK_REFUSED_NO_CONTOUR, 5);
    CHECK_EQ_I64(test, INK_REFUSED_TOO_MANY_LINES, 6);
    CHECK_EQ_I64(test, INK_REFUSED_SINK, 7);
    CHECK_EQ_I64(test, INK_REFUSED_FINISHED, 8);
    CHECK_EQ_U64(test, sizeof(ink_cell), 8);
}

static void ink_test_null_arguments_refused(ctest_t *test) {
    ink_box box = {0, 0, 4, 4};
    ink_work work;
    ink_limit_sink_state state;
    ink_sink sink = ink_test_limit_sink(&state);
    CHECK_EQ_I64(test, ink_begin(NULL, &box, ink_limit_cells, 16), 1);
    CHECK_EQ_I64(test, ink_begin(&work, NULL, ink_limit_cells, 16), 1);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 1);
    CHECK_EQ_I64(test, ink_begin(&work, &box, NULL, 16), 1);
    CHECK_EQ_I64(test, ink_move(NULL, (ink_point){0, 0}), 1);
    CHECK_EQ_I64(test, ink_line(NULL, (ink_point){0, 0}), 1);
    CHECK_EQ_I64(test, ink_quad(NULL, (ink_point){0, 0}, (ink_point){0, 0}), 1);
    CHECK_EQ_I64(test, ink_cubic(NULL, (ink_point){0, 0}, (ink_point){0, 0}, (ink_point){0, 0}), 1);
    CHECK_EQ_I64(test, ink_end(NULL, &sink), 1);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 16), 0);
    CHECK_EQ_I64(test, ink_end(&work, NULL), 1);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 16), 0);
    sink.emit = NULL;
    CHECK_EQ_I64(test, ink_end(&work, &sink), 1);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 16), 0);
    sink = ink_test_limit_sink(&state);
    sink.row_buf = NULL;
    CHECK_EQ_I64(test, ink_end(&work, &sink), 1);
}

static void ink_test_box_dimension_limits(ctest_t *test) {
    ink_work work;
    ink_box zero_w = {0, 0, 0, 1};
    ink_box zero_h = {0, 0, 1, 0};
    ink_box max_w = {0, 0, 2778, 1};
    ink_box over_w = {0, 0, 2779, 1};
    ink_box max_h = {0, 0, 1, 1920};
    ink_box over_h = {0, 0, 1, 1921};
    ink_box max_cells = {0, 0, 1024, 1024};
    ink_box over_cells = {0, 0, 2778, 378};
    CHECK_EQ_I64(test, ink_begin(&work, &zero_w, ink_limit_cells, INK_CELLS_MAX), 2);
    CHECK_EQ_I64(test, ink_begin(&work, &zero_h, ink_limit_cells, INK_CELLS_MAX), 2);
    CHECK_EQ_I64(test, ink_begin(&work, &max_w, ink_limit_cells, INK_CELLS_MAX), 0);
    CHECK_EQ_I64(test, ink_begin(&work, &over_w, ink_limit_cells, INK_CELLS_MAX), 2);
    CHECK_EQ_I64(test, ink_begin(&work, &max_h, ink_limit_cells, INK_CELLS_MAX), 0);
    CHECK_EQ_I64(test, ink_begin(&work, &over_h, ink_limit_cells, INK_CELLS_MAX), 2);
    CHECK_EQ_I64(test, ink_begin(&work, &max_cells, ink_limit_cells, INK_CELLS_MAX), 0);
    CHECK_EQ_I64(test, ink_begin(&work, &over_cells, ink_limit_cells, INK_CELLS_MAX), 2);
}

static void ink_test_box_origin_limits(ctest_t *test) {
    ink_work work;
    ink_box min_ok = {-16384, -16384, 1, 1};
    ink_box min_x_bad = {-16385, -16384, 1, 1};
    ink_box min_y_bad = {-16384, -16385, 1, 1};
    ink_box max_ok = {16383, 16383, 1, 1};
    ink_box max_x_bad = {16384, 16383, 1, 1};
    ink_box max_y_bad = {16383, 16384, 1, 1};
    ink_box int_min_box = {INT32_MIN, 0, 1, 1};
    ink_box int_max_box = {INT32_MAX, 0, 1, 1};
    CHECK_EQ_I64(test, ink_begin(&work, &min_ok, ink_limit_cells, 1), 0);
    CHECK_EQ_I64(test, ink_begin(&work, &min_x_bad, ink_limit_cells, 1), 2);
    CHECK_EQ_I64(test, ink_begin(&work, &min_y_bad, ink_limit_cells, 1), 2);
    CHECK_EQ_I64(test, ink_begin(&work, &max_ok, ink_limit_cells, 1), 0);
    CHECK_EQ_I64(test, ink_begin(&work, &max_x_bad, ink_limit_cells, 1), 2);
    CHECK_EQ_I64(test, ink_begin(&work, &max_y_bad, ink_limit_cells, 1), 2);
    CHECK_EQ_I64(test, ink_begin(&work, &int_min_box, ink_limit_cells, 1), 2);
    CHECK_EQ_I64(test, ink_begin(&work, &int_max_box, ink_limit_cells, 1), 2);
}

static void ink_test_capacity_limits(ctest_t *test) {
    ink_box box = {0, 0, 4, 4};
    ink_work work;
    ink_limit_sink_state state;
    ink_sink sink = ink_test_limit_sink(&state);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 16), 0);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 15), 3);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 16), 0);
    sink.row_cap = 3;
    CHECK_EQ_I64(test, ink_end(&work, &sink), 3);
    CHECK_EQ_U64(test, state.rows_seen, 0);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 16), 0);
    sink.row_cap = 4;
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_U64(test, state.rows_seen, 4);
}

static void ink_test_coord_limits_move_line(ctest_t *test) {
    ink_box box = {0, 0, 2, 2};
    ink_work work;
    ink_point good = {0, 0};
    ink_point min_ok = {-4194304, -4194304};
    ink_point max_ok = {4194304, 4194304};
    ink_point low_x = {-4194305, 0};
    ink_point high_x = {4194305, 0};
    ink_point low_y = {0, -4194305};
    ink_point high_y = {0, 4194305};
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 4), 0);
    CHECK_EQ_I64(test, ink_move(&work, min_ok), 0);
    CHECK_EQ_I64(test, ink_line(&work, max_ok), 0);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 4), 0);
    CHECK_EQ_I64(test, ink_move(&work, low_x), 4);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 4), 0);
    CHECK_EQ_I64(test, ink_move(&work, high_x), 4);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 4), 0);
    CHECK_EQ_I64(test, ink_move(&work, good), 0);
    CHECK_EQ_I64(test, ink_line(&work, low_y), 4);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 4), 0);
    CHECK_EQ_I64(test, ink_move(&work, good), 0);
    CHECK_EQ_I64(test, ink_line(&work, high_y), 4);
}

static void ink_test_coord_limits_curves(ctest_t *test) {
    ink_box box = {0, 0, 2, 2};
    ink_work work;
    ink_point good = {0, 0};
    ink_point min_ok = {-4194304, -4194304};
    ink_point max_ok = {4194304, 4194304};
    ink_point low_x = {-4194305, 0};
    ink_point high_x = {4194305, 0};
    ink_point low_y = {0, -4194305};
    ink_point high_y = {0, 4194305};
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 4), 0);
    CHECK_EQ_I64(test, ink_move(&work, good), 0);
    CHECK_EQ_I64(test, ink_quad(&work, min_ok, max_ok), 0);
    CHECK_EQ_I64(test, ink_cubic(&work, min_ok, max_ok, good), 0);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 4), 0);
    CHECK_EQ_I64(test, ink_move(&work, good), 0);
    CHECK_EQ_I64(test, ink_quad(&work, high_y, good), 4);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 4), 0);
    CHECK_EQ_I64(test, ink_move(&work, good), 0);
    CHECK_EQ_I64(test, ink_quad(&work, good, low_x), 4);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 4), 0);
    CHECK_EQ_I64(test, ink_move(&work, good), 0);
    CHECK_EQ_I64(test, ink_cubic(&work, high_x, good, good), 4);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 4), 0);
    CHECK_EQ_I64(test, ink_move(&work, good), 0);
    CHECK_EQ_I64(test, ink_cubic(&work, good, low_y, good), 4);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 4), 0);
    CHECK_EQ_I64(test, ink_move(&work, good), 0);
    CHECK_EQ_I64(test, ink_cubic(&work, good, good, (ink_point){INT32_MAX, INT32_MIN}), 4);
}

static void ink_test_no_contour_refused(ctest_t *test) {
    ink_box box = {0, 0, 2, 2};
    ink_work work;
    ink_point zero = {0, 0};
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 4), 0);
    CHECK_EQ_I64(test, ink_line(&work, zero), 5);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 4), 0);
    CHECK_EQ_I64(test, ink_quad(&work, zero, zero), 5);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 4), 0);
    CHECK_EQ_I64(test, ink_cubic(&work, zero, zero, zero), 5);
}

static void ink_test_lines_65536_single_cell_and_bound(ctest_t *test) {
    ink_box box = {0, 0, 1, 1};
    ink_work work;
    ink_limit_sink_state state;
    ink_sink sink = ink_test_limit_sink(&state);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 1), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){0, 0}), 0);
    for (uint32_t step = 0u; step < 32768u; step++) {
        CHECK_EQ_I64(test, ink_line(&work, (ink_point){0, 256}), 0);
        CHECK_EQ_I64(test, ink_line(&work, (ink_point){0, 0}), 0);
    }
    CHECK_EQ_U64(test, work.line_count, 65536);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_U64(test, state.last_first, 0);
    CHECK_EQ_I64(test, ink_limit_cells[0].cover, 0);
    CHECK_EQ_I64(test, ink_limit_cells[0].rem, 0);
}

static void ink_test_lines_65536_max_cover_bound(ctest_t *test) {
    ink_box box = {0, 0, 1, 1};
    ink_work work;
    ink_limit_sink_state state;
    ink_sink sink = ink_test_limit_sink(&state);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 1), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){0, 0}), 0);
    for (uint32_t step = 0u; step < 16384u; step++) {
        CHECK_EQ_I64(test, ink_line(&work, (ink_point){0, 256}), 0);
        CHECK_EQ_I64(test, ink_line(&work, (ink_point){256, 256}), 0);
        CHECK_EQ_I64(test, ink_line(&work, (ink_point){256, 0}), 0);
        CHECK_EQ_I64(test, ink_line(&work, (ink_point){0, 0}), 0);
    }
    CHECK_EQ_U64(test, work.line_count, 65536);
    CHECK_EQ_I64(test, ink_limit_cells[0].cover, 4194304);
    CHECK_EQ_I64(test, ink_limit_cells[0].rem, 0);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_U64(test, state.last_first, 255);
}

static void ink_test_lines_65536_negative_and_one_past(ctest_t *test) {
    ink_box box = {0, 0, 1, 1};
    ink_work work;
    ink_limit_sink_state state;
    ink_sink sink = ink_test_limit_sink(&state);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 1), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){0, 0}), 0);
    for (uint32_t step = 0u; step < 16384u; step++) {
        CHECK_EQ_I64(test, ink_line(&work, (ink_point){256, 0}), 0);
        CHECK_EQ_I64(test, ink_line(&work, (ink_point){256, 256}), 0);
        CHECK_EQ_I64(test, ink_line(&work, (ink_point){0, 256}), 0);
        CHECK_EQ_I64(test, ink_line(&work, (ink_point){0, 0}), 0);
    }
    CHECK_EQ_I64(test, ink_limit_cells[0].cover, -4194304);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){0, 256}), 6);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 6);
    CHECK_EQ_U64(test, state.rows_seen, 0);
}

static void ink_test_curve_over_line_limit_emits_nothing(ctest_t *test) {
    ink_box box = {0, 0, 4, 4};
    ink_work work;
    ink_limit_sink_state state;
    ink_sink sink = ink_test_limit_sink(&state);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 16), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){0, 0}), 0);
    for (uint32_t step = 0u; step < 65535u; step++) {
        CHECK_EQ_I64(test, ink_line(&work, (ink_point){0, 0}), 0);
    }
    CHECK_EQ_I64(test, ink_quad(&work, (ink_point){4194304, 0}, (ink_point){0, 256}), 6);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 6);
    CHECK_EQ_U64(test, state.rows_seen, 0);
}

static void ink_test_close_on_end_over_line_limit(ctest_t *test) {
    ink_box box = {0, 0, 4, 4};
    ink_work work;
    ink_limit_sink_state state;
    ink_sink sink = ink_test_limit_sink(&state);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 16), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){0, 0}), 0);
    for (uint32_t step = 0u; step < 65535u; step++) {
        CHECK_EQ_I64(test, ink_line(&work, (ink_point){0, 0}), 0);
    }
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){256, 256}), 0);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 6);
    CHECK_EQ_U64(test, state.rows_seen, 0);
}

static void ink_test_finished_refused_and_sink_failure(ctest_t *test) {
    ink_box box = {0, 0, 2, 2};
    ink_work work;
    ink_limit_sink_state state;
    ink_sink sink = ink_test_limit_sink(&state);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 4), 0);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 8);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){0, 0}), 8);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){0, 0}), 8);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 4), 0);
    sink = ink_test_limit_sink(&state);
    state.has_fail = true;
    state.fail_at = 1;
    CHECK_EQ_I64(test, ink_end(&work, &sink), 7);
    CHECK_EQ_U64(test, state.rows_seen, 1);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 7);
}

static void ink_test_dirty_cells_zeroed_on_begin(ctest_t *test) {
    ink_box box = {0, 0, 4, 2};
    ink_work work;
    ink_limit_sink_state state;
    ink_sink sink = ink_test_limit_sink(&state);
    static const uint8_t expected[4] = {0, 0, 0, 0};
    memset(ink_limit_cells, 0x55, 8u * sizeof ink_limit_cells[0]);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 8), 0);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_MEM(test, state.first_row_buf, 4, expected, 4);
}

static void ink_test_lines_along_box_edges(ctest_t *test) {
    ink_box box = {0, 0, 2, 2};
    ink_work work;
    ink_limit_sink_state state;
    ink_sink sink = ink_test_limit_sink(&state);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 4), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){0, 0}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){512, 0}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){512, 512}), 0);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){0, 512}), 0);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_U64(test, state.first_row_buf[0], 255);
    CHECK_EQ_U64(test, state.first_row_buf[1], 255);
}

static void ink_test_max_cover_65536_same_sign_and_zero_length(ctest_t *test) {
    ink_box box = {0, 0, 1, 1};
    ink_work work;
    ink_limit_sink_state state;
    ink_sink sink = ink_test_limit_sink(&state);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 1), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){0, 0}), 0);
    for (uint32_t step = 0u; step < 32768u; step++) {
        CHECK_EQ_I64(test, ink_line(&work, (ink_point){0, 0}), 0);
        CHECK_EQ_I64(test, ink_line(&work, (ink_point){0, 0}), 0);
    }
    CHECK_EQ_U64(test, work.line_count, 65536);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_U64(test, state.last_first, 0);
}

static void ink_test_nonzero_rem_16383_crossings(ctest_t *test) {
    ink_box box = {0, 0, 1, 1};
    ink_work work;
    ink_limit_sink_state state;
    ink_sink sink = ink_test_limit_sink(&state);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 1), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){1, 0}), 0);
    for (uint32_t step = 0u; step < 16383u; step++) {
        CHECK_EQ_I64(test, ink_line(&work, (ink_point){1, 255}), 0);
        CHECK_EQ_I64(test, ink_line(&work, (ink_point){256, 255}), 0);
        CHECK_EQ_I64(test, ink_line(&work, (ink_point){256, 0}), 0);
        CHECK_EQ_I64(test, ink_line(&work, (ink_point){1, 0}), 0);
    }
    CHECK_EQ_U64(test, work.line_count, 65532);
    CHECK_EQ_I64(test, ink_limit_cells[0].cover, 4161345);
    CHECK_EQ_I64(test, ink_limit_cells[0].rem, 510);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 0);
    CHECK_EQ_U64(test, state.last_first, 255);
}

static void ink_test_refused_run_stays_refused(ctest_t *test) {
    ink_box box = {0, 0, 2, 2};
    ink_work work;
    ink_limit_sink_state state;
    ink_sink sink = ink_test_limit_sink(&state);
    CHECK_EQ_I64(test, ink_begin(&work, &box, ink_limit_cells, 4), 0);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){4194305, 0}), 4);
    CHECK_EQ_I64(test, ink_move(&work, (ink_point){0, 0}), 4);
    CHECK_EQ_I64(test, ink_line(&work, (ink_point){256, 256}), 4);
    CHECK_EQ_I64(test, ink_quad(&work, (ink_point){0, 0}, (ink_point){256, 256}), 4);
    CHECK_EQ_I64(test, ink_cubic(&work, (ink_point){0, 0}, (ink_point){0, 0}, (ink_point){256, 256}), 4);
    CHECK_EQ_I64(test, ink_end(&work, &sink), 4);
    CHECK_EQ_U64(test, state.rows_seen, 0);
}

CTEST_SUITE("ink_limits",
    {"limits_and_codes_pinned", ink_test_limits_and_codes_pinned},
    {"null_arguments_refused", ink_test_null_arguments_refused},
    {"box_dimension_limits", ink_test_box_dimension_limits},
    {"box_origin_limits", ink_test_box_origin_limits},
    {"capacity_limits", ink_test_capacity_limits},
    {"coord_limits_move_line", ink_test_coord_limits_move_line},
    {"coord_limits_curves", ink_test_coord_limits_curves},
    {"no_contour_refused", ink_test_no_contour_refused},
    {"lines_65536_single_cell_and_bound", ink_test_lines_65536_single_cell_and_bound},
    {"lines_65536_max_cover_bound", ink_test_lines_65536_max_cover_bound},
    {"lines_65536_negative_and_one_past", ink_test_lines_65536_negative_and_one_past},
    {"curve_over_line_limit_emits_nothing", ink_test_curve_over_line_limit_emits_nothing},
    {"close_on_end_over_line_limit", ink_test_close_on_end_over_line_limit},
    {"finished_refused_and_sink_failure", ink_test_finished_refused_and_sink_failure},
    {"dirty_cells_zeroed_on_begin", ink_test_dirty_cells_zeroed_on_begin},
    {"lines_along_box_edges", ink_test_lines_along_box_edges},
    {"max_cover_65536_same_sign_and_zero_length", ink_test_max_cover_65536_same_sign_and_zero_length},
    {"nonzero_rem_16383_crossings", ink_test_nonzero_rem_16383_crossings},
    {"refused_run_stays_refused", ink_test_refused_run_stays_refused})
