#include "lib/base/core/bytes.h"
#include "lib/fmt/cff/src/cff_internal.h"

enum {
    CFF_OP_HFLEX = 34,
    CFF_OP_FLEX = 35,
    CFF_OP_HFLEX1 = 36,
    CFF_OP_FLEX1 = 37
};

enum { CFF_STEM_ARGS = 2, CFF_SEAC_ARGS = 4, CFF_SEAC_WIDTH_ARGS = CFF_SEAC_ARGS + 1 };

enum { CFF_HFLEX_DX1, CFF_HFLEX_DX2, CFF_HFLEX_DY2, CFF_HFLEX_DX3, CFF_HFLEX_DX4, CFF_HFLEX_DX5, CFF_HFLEX_DX6, CFF_HFLEX_ARGS };
enum { CFF_HFLEX_SECOND_DX4, CFF_HFLEX_SECOND_DX5, CFF_HFLEX_SECOND_DX6 };

enum {
    CFF_HFLEX1_DX1,
    CFF_HFLEX1_DY1,
    CFF_HFLEX1_DX2,
    CFF_HFLEX1_DY2,
    CFF_HFLEX1_DX3,
    CFF_HFLEX1_DX4,
    CFF_HFLEX1_DX5,
    CFF_HFLEX1_DY5,
    CFF_HFLEX1_DX6,
    CFF_HFLEX1_ARGS
};

/* The second curve of flex1 has one number for its end, d6, in the place of X3. */
enum {
    CFF_FLEX1_D6 = CFF_X3,
    CFF_FLEX1_ARGS = CFF_CURVE_COORDS + CFF_FLEX1_D6 + 1,
    CFF_FLEX_DEPTH_ARGS = 1,
    CFF_FLEX_ARGS = CFF_CURVE_COORDS + CFF_CURVE_COORDS + CFF_FLEX_DEPTH_ARGS
};

static cff_rc_t cff_add_hints(cff_exec_t *exec, bool allow_zero) {
    uint32_t count = exec->stack_len;
    if (!exec->width_checked && (count % CFF_STEM_ARGS) == 1u) {
        count -= 1u;
    }
    exec->width_checked = true;
    exec->stack_len = 0u;
    if ((count % CFF_STEM_ARGS) != 0u) {
        return CFF_BAD_CHARSTRING;
    }
    uint32_t pairs = count / CFF_STEM_ARGS;
    if (!allow_zero && pairs == 0u) {
        return CFF_BAD_CHARSTRING;
    }
    if (pairs > CFF_HINTS_MAX - exec->hint_count) {
        return CFF_TOO_MANY_HINTS;
    }
    exec->hint_count += pairs;
    return CFF_OK;
}

cff_rc_t cff_op_stem(cff_exec_t *exec) {
    if (exec->has_move || exec->has_mask) {
        return CFF_BAD_CHARSTRING;
    }
    return cff_add_hints(exec, false);
}

cff_rc_t cff_op_hintmask(cff_exec_t *exec) {
    if (exec->stack_len > 0u) {
        if (exec->has_move || exec->has_mask) {
            return CFF_BAD_CHARSTRING;
        }
        cff_rc_t status = cff_add_hints(exec, true);
        if (status != CFF_OK) {
            return status;
        }
    } else {
        exec->width_checked = true;
    }
    exec->has_mask = true;
    uint32_t mask_bytes = (exec->hint_count + CORE_BITS_OF_BYTE - 1u) / CORE_BITS_OF_BYTE;
    if (exec->current.end - exec->current.cursor < (size_t)mask_bytes) {
        return CFF_TRUNCATED;
    }
    exec->current.cursor += (size_t)mask_bytes;
    return CFF_OK;
}

cff_rc_t cff_op_endchar(cff_exec_t *exec) {
    uint32_t count = exec->stack_len;
    exec->stack_len = 0u;
    if (count == CFF_SEAC_ARGS || count == CFF_SEAC_WIDTH_ARGS) {
        return CFF_SEAC_REFUSED;
    }
    if (!exec->width_checked && count == 1u) {
        exec->width_checked = true;
        exec->finished = true;
        return CFF_OK;
    }
    if (count != 0u) {
        return CFF_BAD_CHARSTRING;
    }
    exec->width_checked = true;
    exec->finished = true;
    return CFF_OK;
}

static cff_rc_t cff_flex_tail(cff_exec_t *exec, const int32_t deltas[4], int32_t end_x, int32_t end_y) {
    int32_t coords[CFF_CURVE_COORDS];
    if (!cff_add_i32(exec->cur_x, deltas[CFF_X1], &coords[CFF_X1]) ||
        !cff_add_i32(exec->cur_y, deltas[CFF_Y1], &coords[CFF_Y1])) {
        return CFF_COORD_OVERFLOW;
    }
    if (!cff_add_i32(coords[CFF_X1], deltas[CFF_X2], &coords[CFF_X2]) ||
        !cff_add_i32(coords[CFF_Y1], deltas[CFF_Y2], &coords[CFF_Y2])) {
        return CFF_COORD_OVERFLOW;
    }
    coords[CFF_X3] = end_x;
    coords[CFF_Y3] = end_y;
    exec->cur_x = end_x;
    exec->cur_y = end_y;
    return cff_emit_curve(exec, coords);
}

static cff_rc_t cff_hflex_second(cff_exec_t *exec, const int32_t args[3], int32_t start_y) {
    int32_t coords[CFF_CURVE_COORDS];
    if (!cff_add_i32(exec->cur_x, args[CFF_HFLEX_SECOND_DX4], &coords[CFF_X1])) {
        return CFF_COORD_OVERFLOW;
    }
    coords[CFF_Y1] = exec->cur_y;
    if (!cff_add_i32(coords[CFF_X1], args[CFF_HFLEX_SECOND_DX5], &coords[CFF_X2])) {
        return CFF_COORD_OVERFLOW;
    }
    coords[CFF_Y2] = start_y;
    if (!cff_add_i32(coords[CFF_X2], args[CFF_HFLEX_SECOND_DX6], &coords[CFF_X3])) {
        return CFF_COORD_OVERFLOW;
    }
    coords[CFF_Y3] = start_y;
    exec->cur_x = coords[CFF_X3];
    exec->cur_y = start_y;
    return cff_emit_curve(exec, coords);
}

static cff_rc_t cff_op_hflex(cff_exec_t *exec) {
    if (exec->stack_len != CFF_HFLEX_ARGS) {
        return CFF_BAD_CHARSTRING;
    }
    int32_t start_y = exec->cur_y;
    int32_t first[CFF_CURVE_COORDS] = {exec->stack[CFF_HFLEX_DX1], 0, exec->stack[CFF_HFLEX_DX2], exec->stack[CFF_HFLEX_DY2],
                                       exec->stack[CFF_HFLEX_DX3], 0};
    int32_t second[3] = {exec->stack[CFF_HFLEX_DX4], exec->stack[CFF_HFLEX_DX5], exec->stack[CFF_HFLEX_DX6]};
    exec->stack_len = 0u;
    cff_rc_t status = cff_step_curve_deltas(exec, first);
    if (status != CFF_OK) {
        return status;
    }
    return cff_hflex_second(exec, second, start_y);
}

static cff_rc_t cff_op_flex(cff_exec_t *exec) {
    if (exec->stack_len != CFF_FLEX_ARGS) {
        return CFF_BAD_CHARSTRING;
    }
    exec->stack_len = 0u;
    cff_rc_t status = cff_step_curve_deltas(exec, &exec->stack[0]);
    if (status != CFF_OK) {
        return status;
    }
    return cff_step_curve_deltas(exec, &exec->stack[CFF_CURVE_COORDS]);
}

static cff_rc_t cff_hflex1_second(cff_exec_t *exec, const int32_t second[4], int32_t delta_end, int32_t start_y) {
    int32_t mid_x = 0;
    int32_t end_x = 0;
    if (!cff_add_i32(exec->cur_x, second[CFF_X1], &mid_x) ||
        !cff_add_i32(mid_x, second[CFF_X2], &mid_x) ||
        !cff_add_i32(mid_x, delta_end, &end_x)) {
        return CFF_COORD_OVERFLOW;
    }
    return cff_flex_tail(exec, second, end_x, start_y);
}

static cff_rc_t cff_op_hflex1(cff_exec_t *exec) {
    if (exec->stack_len != CFF_HFLEX1_ARGS) {
        return CFF_BAD_CHARSTRING;
    }
    int32_t start_y = exec->cur_y;
    int32_t first[CFF_CURVE_COORDS] = {exec->stack[CFF_HFLEX1_DX1], exec->stack[CFF_HFLEX1_DY1], exec->stack[CFF_HFLEX1_DX2],
                                       exec->stack[CFF_HFLEX1_DY2], exec->stack[CFF_HFLEX1_DX3], 0};
    int32_t second[4] = {exec->stack[CFF_HFLEX1_DX4], 0, exec->stack[CFF_HFLEX1_DX5], exec->stack[CFF_HFLEX1_DY5]};
    exec->stack_len = 0u;
    cff_rc_t status = cff_step_curve_deltas(exec, first);
    if (status != CFF_OK) {
        return status;
    }
    return cff_hflex1_second(exec, second, exec->stack[CFF_HFLEX1_DX6], start_y);
}

static cff_rc_t cff_flex1_second(cff_exec_t *exec, const int32_t tail[5], int32_t start_x, int32_t start_y) {
    int32_t coords[CFF_CURVE_COORDS];
    if (!cff_add_i32(exec->cur_x, tail[CFF_X1], &coords[CFF_X1]) ||
        !cff_add_i32(exec->cur_y, tail[CFF_Y1], &coords[CFF_Y1]) ||
        !cff_add_i32(coords[CFF_X1], tail[CFF_X2], &coords[CFF_X2]) ||
        !cff_add_i32(coords[CFF_Y1], tail[CFF_Y2], &coords[CFF_Y2])) {
        return CFF_COORD_OVERFLOW;
    }
    bool horiz = cff_abs_diff_i32(coords[CFF_X2], start_x) > cff_abs_diff_i32(coords[CFF_Y2], start_y);
    coords[CFF_X3] = start_x;
    coords[CFF_Y3] = start_y;
    bool fits = horiz ? cff_add_i32(coords[CFF_X2], tail[CFF_FLEX1_D6], &coords[CFF_X3])
                      : cff_add_i32(coords[CFF_Y2], tail[CFF_FLEX1_D6], &coords[CFF_Y3]);
    if (!fits) {
        return CFF_COORD_OVERFLOW;
    }
    exec->cur_x = coords[CFF_X3];
    exec->cur_y = coords[CFF_Y3];
    return cff_emit_curve(exec, coords);
}

static cff_rc_t cff_op_flex1(cff_exec_t *exec) {
    if (exec->stack_len != CFF_FLEX1_ARGS) {
        return CFF_BAD_CHARSTRING;
    }
    int32_t start_x = exec->cur_x;
    int32_t start_y = exec->cur_y;
    exec->stack_len = 0u;
    cff_rc_t status = cff_step_curve_deltas(exec, &exec->stack[0]);
    if (status != CFF_OK) {
        return status;
    }
    return cff_flex1_second(exec, &exec->stack[CFF_CURVE_COORDS], start_x, start_y);
}

cff_rc_t cff_op_flex_dispatch(cff_exec_t *exec, uint8_t sub_opcode) {
    if (sub_opcode < CFF_OP_HFLEX || sub_opcode > CFF_OP_FLEX1) {
        return CFF_BAD_OPERATOR;
    }
    if (!exec->has_move) {
        return CFF_BAD_CHARSTRING;
    }
    if (sub_opcode == CFF_OP_HFLEX) {
        return cff_op_hflex(exec);
    }
    if (sub_opcode == CFF_OP_FLEX) {
        return cff_op_flex(exec);
    }
    if (sub_opcode == CFF_OP_HFLEX1) {
        return cff_op_hflex1(exec);
    }
    return cff_op_flex1(exec);
}
