#include "lib/draw/ink/src/ink_internal.h"

#include <string.h>

enum { INK_QUAD_CTRL_WEIGHT = 2, INK_SECOND_DIFF_WEIGHT = 2, INK_CUBIC_CTRL_WEIGHT = 3 };

typedef struct ink_curve_step {
    uint32_t step;
    uint32_t steps;
} ink_curve_step;

typedef struct ink_quad_pts {
    ink_point start;
    ink_point ctrl;
    ink_point end;
} ink_quad_pts;

typedef struct ink_cubic_pts {
    ink_point start;
    ink_point first;
    ink_point second;
    ink_point end;
} ink_cubic_pts;

static bool ink_coord_valid(ink_point point) {
    return point.pos_x >= (int32_t)INK_COORD_MIN && point.pos_x <= (int32_t)INK_COORD_MAX &&
           point.pos_y >= (int32_t)INK_COORD_MIN && point.pos_y <= (int32_t)INK_COORD_MAX;
}

static bool ink_box_dims_valid(const ink_box *box) {
    if (box->width == 0u || box->height == 0u) {
        return false;
    }
    if (box->width > (uint32_t)INK_WIDTH_MAX || box->height > (uint32_t)INK_HEIGHT_MAX) {
        return false;
    }
    uint64_t cell_count = (uint64_t)box->width * (uint64_t)box->height;
    return cell_count <= (uint64_t)INK_CELLS_MAX;
}

static bool ink_box_origin_valid(const ink_box *box) {
    if (box->left < (int32_t)INK_BOX_COORD_MIN || box->top < (int32_t)INK_BOX_COORD_MIN) {
        return false;
    }
    int64_t right = (int64_t)box->left + (int64_t)box->width;
    int64_t bottom = (int64_t)box->top + (int64_t)box->height;
    return right <= (int64_t)INK_BOX_COORD_MAX && bottom <= (int64_t)INK_BOX_COORD_MAX;
}

static uint64_t ink_dist_sq(int64_t delta_x, int64_t delta_y) {
    uint64_t abs_x = delta_x < 0 ? (uint64_t)(-delta_x) : (uint64_t)delta_x;
    uint64_t abs_y = delta_y < 0 ? (uint64_t)(-delta_y) : (uint64_t)delta_y;
    return abs_x * abs_x + abs_y * abs_y;
}

static uint32_t ink_steps_for_metric(uint64_t metric_sq, uint64_t factor) {
    for (uint32_t steps = 1u; steps < (uint32_t)INK_CURVE_STEPS_MAX; steps++) {
        uint64_t bound = factor * (uint64_t)steps * (uint64_t)steps;
        if (metric_sq <= bound * bound) {
            return steps;
        }
    }
    return (uint32_t)INK_CURVE_STEPS_MAX;
}

static uint32_t ink_quad_steps(const ink_quad_pts *curve) {
    int64_t diff_x = (int64_t)curve->start.pos_x - INK_SECOND_DIFF_WEIGHT * (int64_t)curve->ctrl.pos_x + (int64_t)curve->end.pos_x;
    int64_t diff_y = (int64_t)curve->start.pos_y - INK_SECOND_DIFF_WEIGHT * (int64_t)curve->ctrl.pos_y + (int64_t)curve->end.pos_y;
    return ink_steps_for_metric(ink_dist_sq(diff_x, diff_y), (uint64_t)INK_QUAD_TOL_FACTOR);
}

static uint32_t ink_cubic_steps(const ink_cubic_pts *curve) {
    int64_t first_x = (int64_t)curve->start.pos_x - INK_SECOND_DIFF_WEIGHT * (int64_t)curve->first.pos_x + (int64_t)curve->second.pos_x;
    int64_t first_y = (int64_t)curve->start.pos_y - INK_SECOND_DIFF_WEIGHT * (int64_t)curve->first.pos_y + (int64_t)curve->second.pos_y;
    int64_t second_x = (int64_t)curve->first.pos_x - INK_SECOND_DIFF_WEIGHT * (int64_t)curve->second.pos_x + (int64_t)curve->end.pos_x;
    int64_t second_y = (int64_t)curve->first.pos_y - INK_SECOND_DIFF_WEIGHT * (int64_t)curve->second.pos_y + (int64_t)curve->end.pos_y;
    uint64_t sq_first = ink_dist_sq(first_x, first_y);
    uint64_t sq_second = ink_dist_sq(second_x, second_y);
    uint64_t metric_sq = sq_first > sq_second ? sq_first : sq_second;
    return ink_steps_for_metric(metric_sq, (uint64_t)INK_CUBIC_TOL_FACTOR);
}

static ink_point ink_quad_eval(const ink_quad_pts *curve, ink_curve_step param) {
    int64_t fwd = (int64_t)param.step;
    int64_t inv = (int64_t)(param.steps - param.step);
    int64_t den = (int64_t)param.steps * (int64_t)param.steps;
    int64_t w_start = inv * inv;
    int64_t w_ctrl = INK_QUAD_CTRL_WEIGHT * inv * fwd;
    int64_t w_end = fwd * fwd;
    int64_t num_x = w_start * curve->start.pos_x + w_ctrl * curve->ctrl.pos_x + w_end * curve->end.pos_x;
    int64_t num_y = w_start * curve->start.pos_y + w_ctrl * curve->ctrl.pos_y + w_end * curve->end.pos_y;
    ink_point point = {ink_clamp_coord(ink_div_half_up(num_x, den)), ink_clamp_coord(ink_div_half_up(num_y, den))};
    return point;
}

static ink_point ink_cubic_eval(const ink_cubic_pts *curve, ink_curve_step param) {
    int64_t fwd = (int64_t)param.step;
    int64_t inv = (int64_t)(param.steps - param.step);
    int64_t den = (int64_t)param.steps * (int64_t)param.steps * (int64_t)param.steps;
    int64_t w_start = inv * inv * inv;
    int64_t w_first = INK_CUBIC_CTRL_WEIGHT * inv * inv * fwd;
    int64_t w_second = INK_CUBIC_CTRL_WEIGHT * inv * fwd * fwd;
    int64_t w_end = fwd * fwd * fwd;
    int64_t num_x = w_start * curve->start.pos_x + w_first * curve->first.pos_x +
                    w_second * curve->second.pos_x + w_end * curve->end.pos_x;
    int64_t num_y = w_start * curve->start.pos_y + w_first * curve->first.pos_y +
                    w_second * curve->second.pos_y + w_end * curve->end.pos_y;
    ink_point point = {ink_clamp_coord(ink_div_half_up(num_x, den)), ink_clamp_coord(ink_div_half_up(num_y, den))};
    return point;
}

static ink_code ink_check_open_state(ink_work *work) {
    if (work == NULL) {
        return INK_REFUSED_NULL;
    }
    if (work->refused != INK_OK) {
        return work->refused;
    }
    if (work->finished) {
        return INK_REFUSED_FINISHED;
    }
    return INK_OK;
}

static ink_code ink_check_contour(ink_work *work) {
    ink_code status = ink_check_open_state(work);
    if (status != INK_OK) {
        return status;
    }
    if (!work->has_contour) {
        return ink_refuse(work, INK_REFUSED_NO_CONTOUR);
    }
    return INK_OK;
}

static ink_code ink_close_contour(ink_work *work) {
    if (!work->has_contour) {
        return INK_OK;
    }
    if (work->cur_x == work->start_x && work->cur_y == work->start_y) {
        work->has_contour = false;
        return INK_OK;
    }
    ink_point from = {work->cur_x, work->cur_y};
    ink_point dest = {work->start_x, work->start_y};
    ink_code status = ink_add_segment(work, from, dest);
    if (status != INK_OK) {
        return status;
    }
    work->cur_x = work->start_x;
    work->cur_y = work->start_y;
    work->has_contour = false;
    return INK_OK;
}

static ink_code ink_check_sink(const ink_work *work, const ink_sink *sink) {
    if (sink == NULL || sink->emit == NULL || sink->row_buf == NULL) {
        return INK_REFUSED_NULL;
    }
    if (sink->row_cap < (size_t)work->width) {
        return INK_REFUSED_CAPACITY;
    }
    return INK_OK;
}

static void ink_work_store_box(ink_work *work, const ink_box *box, ink_cell *cells, size_t cells_cap) {
    work->cells = cells;
    work->cells_cap = cells_cap;
    work->box_left = box->left;
    work->box_top = box->top;
    work->width = box->width;
    work->height = box->height;
}

static ink_code ink_emit_quad(ink_work *work, const ink_quad_pts *curve, uint32_t steps) {
    ink_point prev = curve->start;
    for (uint32_t step = 1u; step <= steps; step++) {
        ink_point next = step == steps ? curve->end : ink_quad_eval(curve, (ink_curve_step){step, steps});
        ink_code status = ink_add_segment(work, prev, next);
        if (status != INK_OK) {
            return status;
        }
        prev = next;
    }
    work->cur_x = curve->end.pos_x;
    work->cur_y = curve->end.pos_y;
    return INK_OK;
}

static ink_code ink_emit_cubic(ink_work *work, const ink_cubic_pts *curve, uint32_t steps) {
    ink_point prev = curve->start;
    for (uint32_t step = 1u; step <= steps; step++) {
        ink_point next = step == steps ? curve->end : ink_cubic_eval(curve, (ink_curve_step){step, steps});
        ink_code status = ink_add_segment(work, prev, next);
        if (status != INK_OK) {
            return status;
        }
        prev = next;
    }
    work->cur_x = curve->end.pos_x;
    work->cur_y = curve->end.pos_y;
    return INK_OK;
}

ink_code ink_begin(ink_work *work, const ink_box *box, ink_cell *cells, size_t cells_cap) {
    if (work == NULL) {
        return INK_REFUSED_NULL;
    }
    memset(work, 0, sizeof *work);
    if (box == NULL || cells == NULL) {
        return ink_refuse(work, INK_REFUSED_NULL);
    }
    if (!ink_box_dims_valid(box) || !ink_box_origin_valid(box)) {
        return ink_refuse(work, INK_REFUSED_BOX);
    }
    uint64_t cell_count = (uint64_t)box->width * (uint64_t)box->height;
    if ((uint64_t)cells_cap < cell_count) {
        return ink_refuse(work, INK_REFUSED_CAPACITY);
    }
    memset(cells, 0, (size_t)cell_count * sizeof *cells);
    ink_work_store_box(work, box, cells, cells_cap);
    return INK_OK;
}

ink_code ink_move(ink_work *work, ink_point point) {
    ink_code status = ink_check_open_state(work);
    if (status != INK_OK) {
        return status;
    }
    if (!ink_coord_valid(point)) {
        return ink_refuse(work, INK_REFUSED_COORD);
    }
    status = ink_close_contour(work);
    if (status != INK_OK) {
        return status;
    }
    work->start_x = point.pos_x;
    work->start_y = point.pos_y;
    work->cur_x = point.pos_x;
    work->cur_y = point.pos_y;
    work->has_contour = true;
    return INK_OK;
}

ink_code ink_line(ink_work *work, ink_point point) {
    ink_code status = ink_check_contour(work);
    if (status != INK_OK) {
        return status;
    }
    if (!ink_coord_valid(point)) {
        return ink_refuse(work, INK_REFUSED_COORD);
    }
    ink_point from = {work->cur_x, work->cur_y};
    status = ink_add_segment(work, from, point);
    if (status != INK_OK) {
        return status;
    }
    work->cur_x = point.pos_x;
    work->cur_y = point.pos_y;
    return INK_OK;
}

ink_code ink_quad(ink_work *work, ink_point control, ink_point end) {
    ink_code status = ink_check_contour(work);
    if (status != INK_OK) {
        return status;
    }
    if (!ink_coord_valid(control) || !ink_coord_valid(end)) {
        return ink_refuse(work, INK_REFUSED_COORD);
    }
    ink_quad_pts curve = {{work->cur_x, work->cur_y}, control, end};
    uint32_t steps = ink_quad_steps(&curve);
    if (work->line_count > (uint32_t)INK_LINES_MAX - steps) {
        return ink_refuse(work, INK_REFUSED_TOO_MANY_LINES);
    }
    return ink_emit_quad(work, &curve, steps);
}

ink_code ink_cubic(ink_work *work, ink_point first, ink_point second, ink_point end) {
    ink_code status = ink_check_contour(work);
    if (status != INK_OK) {
        return status;
    }
    if (!ink_coord_valid(first) || !ink_coord_valid(second) || !ink_coord_valid(end)) {
        return ink_refuse(work, INK_REFUSED_COORD);
    }
    ink_cubic_pts curve = {{work->cur_x, work->cur_y}, first, second, end};
    uint32_t steps = ink_cubic_steps(&curve);
    if (work->line_count > (uint32_t)INK_LINES_MAX - steps) {
        return ink_refuse(work, INK_REFUSED_TOO_MANY_LINES);
    }
    return ink_emit_cubic(work, &curve, steps);
}

ink_code ink_end(ink_work *work, const ink_sink *sink) {
    ink_code status = ink_check_open_state(work);
    if (status != INK_OK) {
        return status;
    }
    status = ink_check_sink(work, sink);
    if (status != INK_OK) {
        return ink_refuse(work, status);
    }
    status = ink_close_contour(work);
    if (status != INK_OK) {
        return status;
    }
    status = ink_emit_all_rows(work, sink);
    if (status != INK_OK) {
        return ink_refuse(work, status);
    }
    work->finished = true;
    return INK_OK;
}
