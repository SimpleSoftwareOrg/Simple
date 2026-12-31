#include "lib/draw/ink/src/ink_internal.h"

#include <limits.h>

static const int64_t INK_HALF_DIVISOR = 2;
static const int64_t INK_EDGE_DOUBLE = 2;
static const uint64_t INK_AREA_HALF = 2u;

ink_code ink_refuse(ink_work *work, ink_code code) {
    work->refused = code;
    return code;
}

int64_t ink_div_nearest(int64_t num, int64_t den) {
    int64_t half = den / INK_HALF_DIVISOR;
    if (num >= 0) {
        return (num + half) / den;
    }
    return -((-num + half) / den);
}

int64_t ink_div_half_up(int64_t num, int64_t den) {
    int64_t sum = num + den / INK_HALF_DIVISOR;
    int64_t quot = sum / den;
    return sum % den < 0 ? quot - 1 : quot;
}

int32_t ink_clamp_i32(int64_t value) {
    if (value < INT32_MIN) {
        return INT32_MIN;
    }
    if (value > INT32_MAX) {
        return INT32_MAX;
    }
    if (value >= 0) {
        return value & INT32_MAX;
    }
    int64_t mag = -(value + 1);
    if (mag < 0 || mag > INT32_MAX) {
        return INT32_MIN;
    }
    int32_t pos = mag & INT32_MAX;
    return -pos - 1;
}

int32_t ink_clamp_coord(int64_t value) {
    if (value < INK_COORD_MIN) {
        return INK_COORD_MIN;
    }
    if (value > INK_COORD_MAX) {
        return INK_COORD_MAX;
    }
    return ink_clamp_i32(value);
}

uint32_t ink_u32_from_i64(int64_t value) {
    if (value <= 0) {
        return 0u;
    }
    if (value >= UINT32_MAX) {
        return UINT32_MAX;
    }
    return value & UINT32_MAX;
}

static void ink_cell_add(ink_work *work, uint32_t row, uint32_t col, int64_t delta) {
    size_t index = (size_t)row * (size_t)work->width + (size_t)col;
    int64_t sum = (int64_t)work->cells[index].rem + delta;
    int64_t carry = 0;
    int64_t remain = 0;
    if (sum >= 0) {
        carry = sum / (int64_t)INK_REM_BASE;
        remain = sum % (int64_t)INK_REM_BASE;
    } else {
        int64_t mag = -sum;
        carry = -((mag + (int64_t)INK_REM_BASE - 1) / (int64_t)INK_REM_BASE);
        remain = sum - carry * (int64_t)INK_REM_BASE;
    }
    work->cells[index].cover = ink_clamp_i32((int64_t)work->cells[index].cover + carry);
    work->cells[index].rem = ink_clamp_i32(remain);
}

static void ink_cell_add_cover(ink_work *work, uint32_t row, uint32_t col, int64_t delta_cover) {
    size_t index = (size_t)row * (size_t)work->width + (size_t)col;
    work->cells[index].cover = ink_clamp_i32((int64_t)work->cells[index].cover + delta_cover);
}

static void ink_cell_add_edge(ink_work *work, const ink_cell_hit *hit) {
    int64_t delta_here = hit->signed_dy * ((int64_t)INK_REM_BASE - hit->fx_sum);
    int64_t delta_next = hit->signed_dy * hit->fx_sum;
    ink_cell_add(work, hit->row, hit->col, delta_here);
    if (hit->col + 1u < work->width) {
        ink_cell_add(work, hit->row, hit->col + 1u, delta_next);
    }
}

static ink_span ink_span_from_edge(const ink_edge *seg) {
    ink_span span;
    if (seg->start_x < seg->end_x) {
        span.left_x = seg->start_x;
        span.left_y = seg->start_y;
        span.right_x = seg->end_x;
        span.right_y = seg->end_y;
        span.dir = seg->dir;
    } else {
        span.left_x = seg->end_x;
        span.left_y = seg->end_y;
        span.right_x = seg->start_x;
        span.right_y = seg->start_y;
        span.dir = -seg->dir;
    }
    return span;
}

static int64_t ink_span_y(const ink_span *span, int64_t bound) {
    if (bound >= span->right_x) {
        return span->right_y;
    }
    int64_t rise = (bound - span->left_x) * (span->right_y - span->left_y);
    return span->left_y + ink_div_nearest(rise, span->right_x - span->left_x);
}

static int64_t ink_span_cut_left(ink_work *work, uint32_t row, const ink_span *span, int64_t low_x) {
    int64_t low_y = ink_span_y(span, low_x);
    ink_cell_add_cover(work, row, 0u, (int64_t)span->dir * (low_y - span->left_y));
    return low_y;
}

static void ink_raster_span(ink_work *work, uint32_t row, const ink_span *span) {
    int64_t box_width = (int64_t)work->width * (int64_t)INK_SUBPIX;
    int64_t low_x = span->left_x < 0 ? 0 : span->left_x;
    int64_t high_x = span->right_x > box_width ? box_width : span->right_x;
    uint32_t first_col = ink_u32_from_i64(low_x / (int64_t)INK_SUBPIX);
    uint32_t last_col = ink_u32_from_i64((high_x - 1) / (int64_t)INK_SUBPIX);
    int64_t prev_y = ink_span_cut_left(work, row, span, low_x);
    for (uint32_t col = first_col; col <= last_col; col++) {
        int64_t col_x0 = (int64_t)col * (int64_t)INK_SUBPIX;
        int64_t seg_x0 = col == first_col ? low_x : col_x0;
        int64_t seg_x1 = col == last_col ? high_x : col_x0 + (int64_t)INK_SUBPIX;
        int64_t next_y = ink_span_y(span, seg_x1);
        ink_cell_hit hit = {row, col, (int64_t)span->dir * (next_y - prev_y), (seg_x0 - col_x0) + (seg_x1 - col_x0)};
        ink_cell_add_edge(work, &hit);
        prev_y = next_y;
    }
}

static void ink_raster_clipped_seg(ink_work *work, uint32_t row, const ink_edge *seg) {
    if (seg->start_x == seg->end_x) {
        uint32_t col = ink_u32_from_i64(seg->start_x / (int64_t)INK_SUBPIX);
        int64_t frac_x = seg->start_x % (int64_t)INK_SUBPIX;
        ink_cell_hit hit = {row, col, (int64_t)seg->dir * (seg->end_y - seg->start_y), INK_EDGE_DOUBLE * frac_x};
        ink_cell_add_edge(work, &hit);
        return;
    }
    ink_span span = ink_span_from_edge(seg);
    ink_raster_span(work, row, &span);
}

static void ink_raster_row_seg(ink_work *work, uint32_t row, ink_edge seg) {
    int64_t box_width = (int64_t)work->width * (int64_t)INK_SUBPIX;
    if (seg.start_x <= 0 && seg.end_x <= 0) {
        ink_cell_add_cover(work, row, 0u, (int64_t)seg.dir * (seg.end_y - seg.start_y));
        return;
    }
    if (seg.start_x >= box_width && seg.end_x >= box_width) {
        return;
    }
    ink_raster_clipped_seg(work, row, &seg);
}

static void ink_edge_flip(ink_edge *edge) {
    int64_t swap_x = edge->start_x;
    int64_t swap_y = edge->start_y;
    edge->start_x = edge->end_x;
    edge->start_y = edge->end_y;
    edge->end_x = swap_x;
    edge->end_y = swap_y;
    edge->dir = -1;
}

static ink_edge ink_canonical_edge(const ink_work *work, ink_point from, ink_point dest) {
    int64_t off_x = (int64_t)work->box_left * (int64_t)INK_SUBPIX;
    int64_t off_y = (int64_t)work->box_top * (int64_t)INK_SUBPIX;
    ink_edge edge = {
        (int64_t)from.pos_x - off_x,
        (int64_t)from.pos_y - off_y,
        (int64_t)dest.pos_x - off_x,
        (int64_t)dest.pos_y - off_y,
        1
    };
    if (edge.start_y > edge.end_y) {
        ink_edge_flip(&edge);
    }
    return edge;
}

static void ink_raster_edge_row(ink_work *work, const ink_edge *edge, uint32_t row) {
    int64_t delta_x = edge->end_x - edge->start_x;
    int64_t delta_y = edge->end_y - edge->start_y;
    int64_t row_top = (int64_t)row * (int64_t)INK_SUBPIX;
    int64_t row_bot = row_top + (int64_t)INK_SUBPIX;
    int64_t seg_y0 = edge->start_y > row_top ? edge->start_y : row_top;
    int64_t seg_y1 = edge->end_y < row_bot ? edge->end_y : row_bot;
    int64_t seg_x0 = seg_y0 == edge->start_y ? edge->start_x
                                             : edge->start_x + ink_div_nearest(delta_x * (seg_y0 - edge->start_y), delta_y);
    int64_t seg_x1 = seg_y1 == edge->end_y ? edge->end_x
                                           : edge->start_x + ink_div_nearest(delta_x * (seg_y1 - edge->start_y), delta_y);
    ink_edge row_seg = {seg_x0, seg_y0 - row_top, seg_x1, seg_y1 - row_top, edge->dir};
    ink_raster_row_seg(work, row, row_seg);
}

static void ink_raster_edge(ink_work *work, const ink_edge *edge) {
    int64_t box_height = (int64_t)work->height * (int64_t)INK_SUBPIX;
    if (edge->start_y == edge->end_y || edge->end_y <= 0 || edge->start_y >= box_height) {
        return;
    }
    uint32_t first_row = edge->start_y <= 0 ? 0u : ink_u32_from_i64(edge->start_y / (int64_t)INK_SUBPIX);
    uint32_t last_row = edge->end_y >= box_height ? work->height - 1u
                                                  : ink_u32_from_i64((edge->end_y - 1) / (int64_t)INK_SUBPIX);
    for (uint32_t row = first_row; row <= last_row; row++) {
        ink_raster_edge_row(work, edge, row);
    }
}

ink_code ink_add_segment(ink_work *work, ink_point from, ink_point dest) {
    if (work->line_count >= (uint32_t)INK_LINES_MAX) {
        return ink_refuse(work, INK_REFUSED_TOO_MANY_LINES);
    }
    work->line_count = work->line_count + 1u;
    ink_edge edge = ink_canonical_edge(work, from, dest);
    ink_raster_edge(work, &edge);
    return INK_OK;
}

static void ink_accum_cell(int32_t *acc_cover, int32_t *acc_rem, ink_cell cell) {
    int32_t rem_sum = *acc_rem + cell.rem;
    if (rem_sum >= (int32_t)INK_REM_BASE) {
        *acc_rem = rem_sum - (int32_t)INK_REM_BASE;
        *acc_cover = *acc_cover + cell.cover + 1;
        return;
    }
    *acc_rem = rem_sum;
    *acc_cover = *acc_cover + cell.cover;
}

static uint8_t ink_coverage_byte(int32_t cover, int32_t rem) {
    int64_t total = (int64_t)cover * (int64_t)INK_REM_BASE + (int64_t)rem;
    uint64_t mag = total < 0 ? (uint64_t)(-total) : (uint64_t)total;
    if (mag >= (uint64_t)INK_FULL_AREA) {
        return UINT8_MAX;
    }
    uint64_t scaled = (mag * (uint64_t)INK_COVERAGE_MAX + (uint64_t)INK_FULL_AREA / INK_AREA_HALF) / (uint64_t)INK_FULL_AREA;
    if (scaled >= UINT8_MAX) {
        return UINT8_MAX;
    }
    return scaled & UINT8_MAX;
}

static ink_code ink_emit_row(const ink_work *work, const ink_sink *sink, uint32_t row) {
    int32_t acc_cover = 0;
    int32_t acc_rem = 0;
    size_t base = (size_t)row * (size_t)work->width;
    for (uint32_t col = 0u; col < work->width; col++) {
        ink_accum_cell(&acc_cover, &acc_rem, work->cells[base + (size_t)col]);
        sink->row_buf[col] = ink_coverage_byte(acc_cover, acc_rem);
    }
    if (!sink->emit(sink->context, row, sink->row_buf, (size_t)work->width)) {
        return INK_REFUSED_SINK;
    }
    return INK_OK;
}

ink_code ink_emit_all_rows(const ink_work *work, const ink_sink *sink) {
    for (uint32_t row = 0u; row < work->height; row++) {
        ink_code status = ink_emit_row(work, sink, row);
        if (status != INK_OK) {
            return status;
        }
    }
    return INK_OK;
}
