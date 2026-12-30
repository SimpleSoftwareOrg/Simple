#include "lib/fmt/cff/src/cff_internal.h"

enum { CFF_STEP_CONTROL_1, CFF_STEP_CONTROL_2, CFF_STEP_CURVE_END, CFF_STEP_POINTS };

/* The numbers of a curve that starts or ends along an axis; a fifth number is the change along the other axis. */
enum { CFF_AXIS_START, CFF_AXIS_DXB, CFF_AXIS_DYB, CFF_AXIS_END, CFF_AXIS_ARGS, CFF_AXIS_EXTRA = CFF_AXIS_ARGS, CFF_AXIS_EXTRA_ARGS };

static void cff_store_point(cff_point_t *point, int32_t coord_x, int32_t coord_y) {
    point->coord_x = cff_round_to_256th(coord_x);
    point->coord_y = cff_round_to_256th(coord_y);
}

cff_rc_t cff_emit_move(cff_exec_t *exec, int32_t point_x, int32_t point_y) {
    if (exec->outline->count >= CFF_STEPS_MAX) {
        return CFF_TOO_MANY_STEPS;
    }
    cff_step_t *step = &exec->outline->steps[exec->outline->count];
    step->kind = CFF_STEP_MOVE;
    cff_store_point(&step->points[0], point_x, point_y);
    step->points[CFF_STEP_CONTROL_2].coord_x = 0;
    step->points[CFF_STEP_CONTROL_2].coord_y = 0;
    step->points[CFF_STEP_CURVE_END].coord_x = 0;
    step->points[CFF_STEP_CURVE_END].coord_y = 0;
    exec->outline->count += 1u;
    exec->has_move = true;
    return CFF_OK;
}

cff_rc_t cff_emit_line(cff_exec_t *exec, int32_t point_x, int32_t point_y) {
    if (exec->outline->count >= CFF_STEPS_MAX) {
        return CFF_TOO_MANY_STEPS;
    }
    cff_step_t *step = &exec->outline->steps[exec->outline->count];
    step->kind = CFF_STEP_LINE;
    cff_store_point(&step->points[0], point_x, point_y);
    step->points[CFF_STEP_CONTROL_2].coord_x = 0;
    step->points[CFF_STEP_CONTROL_2].coord_y = 0;
    step->points[CFF_STEP_CURVE_END].coord_x = 0;
    step->points[CFF_STEP_CURVE_END].coord_y = 0;
    exec->outline->count += 1u;
    return CFF_OK;
}

cff_rc_t cff_emit_curve(cff_exec_t *exec, const int32_t coords[6]) {
    if (exec->outline->count >= CFF_STEPS_MAX) {
        return CFF_TOO_MANY_STEPS;
    }
    cff_step_t *step = &exec->outline->steps[exec->outline->count];
    step->kind = CFF_STEP_CURVE;
    cff_store_point(&step->points[CFF_STEP_CONTROL_1], coords[CFF_X1], coords[CFF_Y1]);
    cff_store_point(&step->points[CFF_STEP_CONTROL_2], coords[CFF_X2], coords[CFF_Y2]);
    cff_store_point(&step->points[CFF_STEP_CURVE_END], coords[CFF_X3], coords[CFF_Y3]);
    exec->outline->count += 1u;
    return CFF_OK;
}

cff_rc_t cff_step_curve_deltas(cff_exec_t *exec, const int32_t deltas[6]) {
    int32_t coords[CFF_CURVE_COORDS];
    int32_t pos_x = exec->cur_x;
    int32_t pos_y = exec->cur_y;
    for (uint32_t slot = 0; slot < CFF_STEP_POINTS; slot++) {
        uint32_t idx_x = slot * CFF_POINT_COORDS;
        uint32_t idx_y = idx_x + 1u;
        if (!cff_add_i32(pos_x, deltas[idx_x], &pos_x) ||
            !cff_add_i32(pos_y, deltas[idx_y], &pos_y)) {
            return CFF_COORD_OVERFLOW;
        }
        coords[idx_x] = pos_x;
        coords[idx_y] = pos_y;
    }
    exec->cur_x = pos_x;
    exec->cur_y = pos_y;
    return cff_emit_curve(exec, coords);
}

cff_rc_t cff_advance_and_line(cff_exec_t *exec, int32_t delta_x, int32_t delta_y) {
    int32_t next_x = 0;
    int32_t next_y = 0;
    if (!cff_add_i32(exec->cur_x, delta_x, &next_x) ||
        !cff_add_i32(exec->cur_y, delta_y, &next_y)) {
        return CFF_COORD_OVERFLOW;
    }
    exec->cur_x = next_x;
    exec->cur_y = next_y;
    return cff_emit_line(exec, next_x, next_y);
}

static uint32_t cff_moveto_start(cff_exec_t *exec, uint32_t needed, bool *valid) {
    uint32_t start = 0u;
    if (!exec->width_checked && exec->stack_len == needed + 1u) {
        start = 1u;
    } else if (exec->stack_len != needed) {
        *valid = false;
        return 0u;
    }
    exec->width_checked = true;
    *valid = true;
    return start;
}

cff_rc_t cff_op_moveto(cff_exec_t *exec, uint8_t opcode) {
    uint32_t needed = (opcode == CFF_OP_RMOVETO) ? CFF_POINT_COORDS : 1u;
    bool valid = false;
    uint32_t start = cff_moveto_start(exec, needed, &valid);
    if (!valid) {
        return CFF_BAD_CHARSTRING;
    }
    int32_t delta_x = (opcode == CFF_OP_VMOVETO) ? 0 : exec->stack[start];
    int32_t delta_y = (opcode == CFF_OP_HMOVETO) ? 0 : exec->stack[start + (opcode == CFF_OP_RMOVETO ? 1u : 0u)];
    exec->stack_len = 0u;
    int32_t next_x = 0;
    int32_t next_y = 0;
    if (!cff_add_i32(exec->cur_x, delta_x, &next_x) || !cff_add_i32(exec->cur_y, delta_y, &next_y)) {
        return CFF_COORD_OVERFLOW;
    }
    exec->cur_x = next_x;
    exec->cur_y = next_y;
    return cff_emit_move(exec, next_x, next_y);
}

static cff_rc_t cff_op_rlineto(cff_exec_t *exec) {
    if (exec->stack_len < CFF_POINT_COORDS || (exec->stack_len % CFF_POINT_COORDS) != 0u) {
        return CFF_BAD_CHARSTRING;
    }
    uint32_t count = exec->stack_len;
    exec->stack_len = 0u;
    for (uint32_t slot = 0; slot < count; slot += CFF_POINT_COORDS) {
        cff_rc_t status = cff_advance_and_line(exec, exec->stack[slot], exec->stack[slot + 1u]);
        if (status != CFF_OK) {
            return status;
        }
    }
    return CFF_OK;
}

static cff_rc_t cff_op_hvlineto(cff_exec_t *exec, bool horizontal) {
    if (exec->stack_len < 1u) {
        return CFF_BAD_CHARSTRING;
    }
    uint32_t count = exec->stack_len;
    exec->stack_len = 0u;
    for (uint32_t slot = 0; slot < count; slot++) {
        int32_t delta_x = horizontal ? exec->stack[slot] : 0;
        int32_t delta_y = horizontal ? 0 : exec->stack[slot];
        cff_rc_t status = cff_advance_and_line(exec, delta_x, delta_y);
        if (status != CFF_OK) {
            return status;
        }
        horizontal = !horizontal;
    }
    return CFF_OK;
}

cff_rc_t cff_op_lineto(cff_exec_t *exec, uint8_t opcode) {
    if (!exec->has_move) {
        return CFF_BAD_CHARSTRING;
    }
    if (opcode == CFF_OP_RLINETO) {
        return cff_op_rlineto(exec);
    }
    return cff_op_hvlineto(exec, opcode == CFF_OP_HLINETO);
}

cff_rc_t cff_op_rrcurveto(cff_exec_t *exec) {
    if (!exec->has_move || exec->stack_len < CFF_CURVE_COORDS || (exec->stack_len % CFF_CURVE_COORDS) != 0u) {
        return CFF_BAD_CHARSTRING;
    }
    uint32_t count = exec->stack_len;
    exec->stack_len = 0u;
    for (uint32_t slot = 0; slot < count; slot += CFF_CURVE_COORDS) {
        cff_rc_t status = cff_step_curve_deltas(exec, &exec->stack[slot]);
        if (status != CFF_OK) {
            return status;
        }
    }
    return CFF_OK;
}

cff_rc_t cff_op_rcurveline(cff_exec_t *exec) {
    if (!exec->has_move || exec->stack_len < CFF_CURVE_COORDS + CFF_POINT_COORDS ||
        (exec->stack_len % CFF_CURVE_COORDS) != CFF_POINT_COORDS) {
        return CFF_BAD_CHARSTRING;
    }
    uint32_t curve_end = exec->stack_len - CFF_POINT_COORDS;
    exec->stack_len = 0u;
    for (uint32_t slot = 0; slot < curve_end; slot += CFF_CURVE_COORDS) {
        cff_rc_t status = cff_step_curve_deltas(exec, &exec->stack[slot]);
        if (status != CFF_OK) {
            return status;
        }
    }
    return cff_advance_and_line(exec, exec->stack[curve_end], exec->stack[curve_end + 1u]);
}

cff_rc_t cff_op_rlinecurve(cff_exec_t *exec) {
    if (!exec->has_move || exec->stack_len < CFF_CURVE_COORDS + CFF_POINT_COORDS || (exec->stack_len % CFF_POINT_COORDS) != 0u) {
        return CFF_BAD_CHARSTRING;
    }
    uint32_t line_end = exec->stack_len - CFF_CURVE_COORDS;
    exec->stack_len = 0u;
    for (uint32_t slot = 0; slot < line_end; slot += CFF_POINT_COORDS) {
        cff_rc_t status = cff_advance_and_line(exec, exec->stack[slot], exec->stack[slot + 1u]);
        if (status != CFF_OK) {
            return status;
        }
    }
    return cff_step_curve_deltas(exec, &exec->stack[line_end]);
}

static cff_rc_t cff_axis_step(cff_exec_t *exec, const int32_t *args, int32_t extra, bool vertical_axis) {
    int32_t deltas[CFF_CURVE_COORDS] = {
        vertical_axis ? extra : args[CFF_AXIS_START],
        vertical_axis ? args[CFF_AXIS_START] : extra,
        args[CFF_AXIS_DXB],
        args[CFF_AXIS_DYB],
        vertical_axis ? 0 : args[CFF_AXIS_END],
        vertical_axis ? args[CFF_AXIS_END] : 0
    };
    return cff_step_curve_deltas(exec, deltas);
}

cff_rc_t cff_op_axis_curveto(cff_exec_t *exec, bool vertical_axis) {
    uint32_t rem = exec->stack_len % CFF_AXIS_ARGS;
    if (!exec->has_move || exec->stack_len < CFF_AXIS_ARGS || (rem != 0u && rem != 1u)) {
        return CFF_BAD_CHARSTRING;
    }
    uint32_t count = exec->stack_len;
    uint32_t pos = (rem == 1u) ? 1u : 0u;
    int32_t extra = (rem == 1u) ? exec->stack[0] : 0;
    exec->stack_len = 0u;
    while (pos < count) {
        cff_rc_t status = cff_axis_step(exec, &exec->stack[pos], extra, vertical_axis);
        if (status != CFF_OK) {
            return status;
        }
        extra = 0;
        pos += CFF_AXIS_ARGS;
    }
    return CFF_OK;
}

static cff_rc_t cff_alt_step(cff_exec_t *exec, const int32_t *args, bool vertical_first, bool has_extra) {
    int32_t extra = has_extra ? args[CFF_AXIS_EXTRA] : 0;
    int32_t deltas[CFF_CURVE_COORDS] = {
        vertical_first ? 0 : args[CFF_AXIS_START],
        vertical_first ? args[CFF_AXIS_START] : 0,
        args[CFF_AXIS_DXB],
        args[CFF_AXIS_DYB],
        vertical_first ? args[CFF_AXIS_END] : extra,
        vertical_first ? extra : args[CFF_AXIS_END]
    };
    return cff_step_curve_deltas(exec, deltas);
}

cff_rc_t cff_op_alt_curveto(cff_exec_t *exec, bool vertical_first) {
    uint32_t rem = exec->stack_len % CFF_AXIS_ARGS;
    if (!exec->has_move || exec->stack_len < CFF_AXIS_ARGS || (rem != 0u && rem != 1u)) {
        return CFF_BAD_CHARSTRING;
    }
    uint32_t count = exec->stack_len;
    uint32_t pos = 0u;
    exec->stack_len = 0u;
    while (count - pos >= CFF_AXIS_ARGS) {
        bool has_extra = (count - pos == CFF_AXIS_EXTRA_ARGS);
        cff_rc_t status = cff_alt_step(exec, &exec->stack[pos], vertical_first, has_extra);
        if (status != CFF_OK) {
            return status;
        }
        pos += has_extra ? CFF_AXIS_EXTRA_ARGS : CFF_AXIS_ARGS;
        vertical_first = !vertical_first;
    }
    return CFF_OK;
}
