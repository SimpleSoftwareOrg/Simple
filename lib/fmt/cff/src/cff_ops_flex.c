#include "lib/fmt/cff/src/cff_internal.h"

static cff_rc_t cff_add_hints(cff_exec_t *exec, bool allow_zero) {
    uint32_t count = exec->stack_len;
    if (!exec->width_checked && (count % 2u) == 1u) {
        count -= 1u;
    }
    exec->width_checked = true;
    exec->stack_len = 0u;
    if ((count % 2u) != 0u) {
        return CFF_BAD_CHARSTRING;
    }
    uint32_t pairs = count / 2u;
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
    uint32_t mask_bytes = (exec->hint_count + 7u) / 8u;
    if (exec->current.end - exec->current.cursor < (size_t)mask_bytes) {
        return CFF_TRUNCATED;
    }
    exec->current.cursor += (size_t)mask_bytes;
    return CFF_OK;
}

cff_rc_t cff_op_endchar(cff_exec_t *exec) {
    uint32_t count = exec->stack_len;
    exec->stack_len = 0u;
    if (count == 4u || count == 5u) {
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
    int32_t coords[6];
    if (!cff_add_i32(exec->cur_x, deltas[0], &coords[0]) ||
        !cff_add_i32(exec->cur_y, deltas[1], &coords[1])) {
        return CFF_COORD_OVERFLOW;
    }
    if (!cff_add_i32(coords[0], deltas[2], &coords[2]) ||
        !cff_add_i32(coords[1], deltas[3], &coords[3])) {
        return CFF_COORD_OVERFLOW;
    }
    coords[4] = end_x;
    coords[5] = end_y;
    exec->cur_x = end_x;
    exec->cur_y = end_y;
    return cff_emit_curve(exec, coords);
}

static cff_rc_t cff_hflex_second(cff_exec_t *exec, const int32_t args[3], int32_t start_y) {
    int32_t coords[6];
    if (!cff_add_i32(exec->cur_x, args[0], &coords[0])) {
        return CFF_COORD_OVERFLOW;
    }
    coords[1] = exec->cur_y;
    if (!cff_add_i32(coords[0], args[1], &coords[2])) {
        return CFF_COORD_OVERFLOW;
    }
    coords[3] = start_y;
    if (!cff_add_i32(coords[2], args[2], &coords[4])) {
        return CFF_COORD_OVERFLOW;
    }
    coords[5] = start_y;
    exec->cur_x = coords[4];
    exec->cur_y = start_y;
    return cff_emit_curve(exec, coords);
}

static cff_rc_t cff_op_hflex(cff_exec_t *exec) {
    if (exec->stack_len != 7u) {
        return CFF_BAD_CHARSTRING;
    }
    int32_t start_y = exec->cur_y;
    int32_t first[6] = {exec->stack[0], 0, exec->stack[1], exec->stack[2], exec->stack[3], 0};
    int32_t second[3] = {exec->stack[4], exec->stack[5], exec->stack[6]};
    exec->stack_len = 0u;
    cff_rc_t status = cff_step_curve_deltas(exec, first);
    if (status != CFF_OK) {
        return status;
    }
    return cff_hflex_second(exec, second, start_y);
}

static cff_rc_t cff_op_flex(cff_exec_t *exec) {
    if (exec->stack_len != 13u) {
        return CFF_BAD_CHARSTRING;
    }
    exec->stack_len = 0u;
    cff_rc_t status = cff_step_curve_deltas(exec, &exec->stack[0]);
    if (status != CFF_OK) {
        return status;
    }
    return cff_step_curve_deltas(exec, &exec->stack[6]);
}

static cff_rc_t cff_hflex1_second(cff_exec_t *exec, const int32_t second[4], int32_t delta_end, int32_t start_y) {
    int32_t mid_x = 0;
    int32_t end_x = 0;
    if (!cff_add_i32(exec->cur_x, second[0], &mid_x) ||
        !cff_add_i32(mid_x, second[2], &mid_x) ||
        !cff_add_i32(mid_x, delta_end, &end_x)) {
        return CFF_COORD_OVERFLOW;
    }
    return cff_flex_tail(exec, second, end_x, start_y);
}

static cff_rc_t cff_op_hflex1(cff_exec_t *exec) {
    if (exec->stack_len != 9u) {
        return CFF_BAD_CHARSTRING;
    }
    int32_t start_y = exec->cur_y;
    int32_t first[6] = {exec->stack[0], exec->stack[1], exec->stack[2], exec->stack[3], exec->stack[4], 0};
    int32_t second[4] = {exec->stack[5], 0, exec->stack[6], exec->stack[7]};
    exec->stack_len = 0u;
    cff_rc_t status = cff_step_curve_deltas(exec, first);
    if (status != CFF_OK) {
        return status;
    }
    return cff_hflex1_second(exec, second, exec->stack[8], start_y);
}

static cff_rc_t cff_flex1_second(cff_exec_t *exec, const int32_t tail[5], int32_t start_x, int32_t start_y) {
    int32_t coords[6];
    if (!cff_add_i32(exec->cur_x, tail[0], &coords[0]) ||
        !cff_add_i32(exec->cur_y, tail[1], &coords[1]) ||
        !cff_add_i32(coords[0], tail[2], &coords[2]) ||
        !cff_add_i32(coords[1], tail[3], &coords[3])) {
        return CFF_COORD_OVERFLOW;
    }
    bool horiz = cff_abs_diff_i32(coords[2], start_x) > cff_abs_diff_i32(coords[3], start_y);
    coords[4] = start_x;
    coords[5] = start_y;
    bool fits = horiz ? cff_add_i32(coords[2], tail[4], &coords[4])
                      : cff_add_i32(coords[3], tail[4], &coords[5]);
    if (!fits) {
        return CFF_COORD_OVERFLOW;
    }
    exec->cur_x = coords[4];
    exec->cur_y = coords[5];
    return cff_emit_curve(exec, coords);
}

static cff_rc_t cff_op_flex1(cff_exec_t *exec) {
    if (exec->stack_len != 11u) {
        return CFF_BAD_CHARSTRING;
    }
    int32_t start_x = exec->cur_x;
    int32_t start_y = exec->cur_y;
    exec->stack_len = 0u;
    cff_rc_t status = cff_step_curve_deltas(exec, &exec->stack[0]);
    if (status != CFF_OK) {
        return status;
    }
    return cff_flex1_second(exec, &exec->stack[6], start_x, start_y);
}

cff_rc_t cff_op_flex_dispatch(cff_exec_t *exec, uint8_t sub_opcode) {
    if (sub_opcode < 34u || sub_opcode > 37u) {
        return CFF_BAD_OPERATOR;
    }
    if (!exec->has_move) {
        return CFF_BAD_CHARSTRING;
    }
    if (sub_opcode == 34u) {
        return cff_op_hflex(exec);
    }
    if (sub_opcode == 35u) {
        return cff_op_flex(exec);
    }
    if (sub_opcode == 36u) {
        return cff_op_hflex1(exec);
    }
    return cff_op_flex1(exec);
}
