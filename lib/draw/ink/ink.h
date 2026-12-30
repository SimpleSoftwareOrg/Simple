#ifndef LIB_DRAW_INK_INK_H
#define LIB_DRAW_INK_INK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    INK_SUBPIX = 256,
    INK_COORD_MIN = -4194304,
    INK_COORD_MAX = 4194304,
    INK_BOX_COORD_MIN = -16384,
    INK_BOX_COORD_MAX = 16384,
    INK_WIDTH_MAX = 2778,
    INK_HEIGHT_MAX = 1920,
    INK_CELLS_MAX = 1048576,
    INK_LINES_MAX = 65536,
    INK_CURVE_STEPS_MAX = 64,
    INK_COVER_ABS_MAX = 16777216,
    INK_REM_BASE = 512
};

typedef enum ink_code {
    INK_OK = 0,
    INK_REFUSED_NULL = 1,
    INK_REFUSED_BOX = 2,
    INK_REFUSED_CAPACITY = 3,
    INK_REFUSED_COORD = 4,
    INK_REFUSED_NO_CONTOUR = 5,
    INK_REFUSED_TOO_MANY_LINES = 6,
    INK_REFUSED_SINK = 7,
    INK_REFUSED_FINISHED = 8
} ink_code;

typedef struct ink_point {
    int32_t pos_x;
    int32_t pos_y;
} ink_point;

typedef struct ink_box {
    int32_t left;
    int32_t top;
    uint32_t width;
    uint32_t height;
} ink_box;

typedef struct ink_cell {
    int32_t cover;
    int32_t rem;
} ink_cell;

typedef bool (*ink_row_fn)(void *context, uint32_t row, const uint8_t *coverage, size_t width);

typedef struct ink_sink {
    ink_row_fn emit;
    void *context;
    uint8_t *row_buf;
    size_t row_cap;
} ink_sink;

typedef struct ink_work {
    ink_cell *cells;
    size_t cells_cap;
    int32_t box_left;
    int32_t box_top;
    uint32_t width;
    uint32_t height;
    int32_t start_x;
    int32_t start_y;
    int32_t cur_x;
    int32_t cur_y;
    uint32_t line_count;
    ink_code refused;
    bool has_contour;
    bool finished;
} ink_work;

__attribute__((warn_unused_result)) ink_code ink_begin(ink_work *work, const ink_box *box, ink_cell *cells, size_t cells_cap);
__attribute__((warn_unused_result)) ink_code ink_move(ink_work *work, ink_point point);
__attribute__((warn_unused_result)) ink_code ink_line(ink_work *work, ink_point point);
__attribute__((warn_unused_result)) ink_code ink_quad(ink_work *work, ink_point control, ink_point end);
__attribute__((warn_unused_result)) ink_code ink_cubic(ink_work *work, ink_point first, ink_point second, ink_point end);
__attribute__((warn_unused_result)) ink_code ink_end(ink_work *work, const ink_sink *sink);

#endif
