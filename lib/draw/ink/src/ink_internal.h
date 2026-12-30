#ifndef LIB_DRAW_INK_SRC_INK_INTERNAL_H
#define LIB_DRAW_INK_SRC_INK_INTERNAL_H

#include "lib/draw/ink/ink.h"

enum {
    INK_FULL_AREA = 131072,
    INK_QUAD_TOL_FACTOR = 48,
    INK_CUBIC_TOL_FACTOR = 16,
    INK_COVERAGE_MAX = 255
};

typedef struct ink_edge {
    int64_t start_x;
    int64_t start_y;
    int64_t end_x;
    int64_t end_y;
    int32_t dir;
} ink_edge;

typedef struct ink_span {
    int64_t left_x;
    int64_t left_y;
    int64_t right_x;
    int64_t right_y;
    int32_t dir;
} ink_span;

typedef struct ink_cell_hit {
    uint32_t row;
    uint32_t col;
    int64_t signed_dy;
    int64_t fx_sum;
} ink_cell_hit;

__attribute__((warn_unused_result)) int64_t ink_div_nearest(int64_t num, int64_t den);
__attribute__((warn_unused_result)) int64_t ink_div_half_up(int64_t num, int64_t den);
__attribute__((warn_unused_result)) int32_t ink_clamp_i32(int64_t value);
__attribute__((warn_unused_result)) int32_t ink_clamp_coord(int64_t value);
__attribute__((warn_unused_result)) uint32_t ink_u32_from_i64(int64_t value);
__attribute__((warn_unused_result)) ink_code ink_refuse(ink_work *work, ink_code code);
__attribute__((warn_unused_result)) ink_code ink_add_segment(ink_work *work, ink_point from, ink_point dest);
__attribute__((warn_unused_result)) ink_code ink_emit_all_rows(const ink_work *work, const ink_sink *sink);

#endif
