#include "lib/base/core/bytes.h"
#include "lib/fmt/cff/src/cff_internal.h"

#include <string.h>

enum { CFF_CHARSTRING_FIXED = 255 };

static cff_rc_t cff_push_num(cff_exec_t *exec, int32_t value) {
    if (exec->stack_len >= CFF_STACK_MAX) {
        return CFF_STACK_OVERFLOW;
    }
    exec->stack[exec->stack_len] = value;
    exec->stack_len += 1u;
    return CFF_OK;
}

static cff_rc_t cff_read_cs_short(cff_exec_t *exec) {
    if (exec->current.end - exec->current.cursor < CFF_NUM_SHORT_SIZE) {
        return CFF_TRUNCATED;
    }
    uint32_t raw = (uint32_t)core_load_be16(exec->face->table + exec->current.cursor);
    exec->current.cursor += CFF_NUM_SHORT_SIZE;
    uint32_t extended = (raw > INT16_MAX) ? (raw | ~(uint32_t)UINT16_MAX) : raw;
    return cff_push_num(exec, cff_i16_to_fixed(cff_u32_to_i32(extended)));
}

static cff_rc_t cff_read_cs_fixed(cff_exec_t *exec) {
    if (exec->current.end - exec->current.cursor < CFF_NUM_LONG_SIZE) {
        return CFF_TRUNCATED;
    }
    uint32_t raw = core_load_be32(exec->face->table + exec->current.cursor);
    exec->current.cursor += CFF_NUM_LONG_SIZE;
    return cff_push_num(exec, cff_u32_to_i32(raw));
}

static cff_rc_t cff_read_cs_two_byte(cff_exec_t *exec, uint8_t lead) {
    if (exec->current.end - exec->current.cursor < 1u) {
        return CFF_TRUNCATED;
    }
    int32_t extra = (int32_t)exec->face->table[exec->current.cursor];
    exec->current.cursor += 1u;
    int32_t whole = 0;
    if (lead <= CFF_NUM_PLUS_LAST) {
        whole = ((int32_t)lead - CFF_NUM_PLUS_FIRST) * CFF_NUM_PAIR_STEP + extra + CFF_NUM_PAIR_LEAST;
    } else {
        whole = -((int32_t)lead - CFF_NUM_MINUS_FIRST) * CFF_NUM_PAIR_STEP - extra - CFF_NUM_PAIR_LEAST;
    }
    return cff_push_num(exec, cff_i16_to_fixed(whole));
}

static cff_rc_t cff_read_cs_num(cff_exec_t *exec, uint8_t lead) {
    if (lead == CFF_NUM_SHORT) {
        return cff_read_cs_short(exec);
    }
    if (lead == CFF_CHARSTRING_FIXED) {
        return cff_read_cs_fixed(exec);
    }
    if (lead <= CFF_NUM_BYTE_LAST) {
        return cff_push_num(exec, cff_i16_to_fixed((int32_t)lead - CFF_NUM_BYTE_ZERO));
    }
    return cff_read_cs_two_byte(exec, lead);
}

static bool cff_subr_active(const cff_exec_t *exec, uint8_t is_global, uint16_t slot) {
    if (exec->current.is_top == 0u && exec->current.is_global == is_global && exec->current.subr_index == slot) {
        return true;
    }
    for (uint32_t depth = 0; depth < exec->call_depth; depth++) {
        const cff_frame_t *frame = &exec->call_stack[depth];
        if (frame->is_top == 0u && frame->is_global == is_global && frame->subr_index == slot) {
            return true;
        }
    }
    return false;
}

static cff_rc_t cff_push_frame(cff_exec_t *exec, uint8_t is_global, uint16_t slot, cff_span_t span) {
    if (span.start > CFF_TABLE_MAX || span.end > CFF_TABLE_MAX) {
        return CFF_BAD_OFFSET;
    }
    uint32_t cursor = 0u;
    uint32_t end = 0u;
    if (!cff_narrow_u32(span.start, &cursor) || !cff_narrow_u32(span.end, &end)) {
        return CFF_BAD_OFFSET;
    }
    exec->call_stack[exec->call_depth] = exec->current;
    exec->call_depth += 1u;
    exec->current.is_top = 0u;
    exec->current.is_global = is_global;
    exec->current.subr_index = slot;
    exec->current.cursor = cursor;
    exec->current.end = end;
    return CFF_OK;
}

static cff_rc_t cff_enter_subr(cff_exec_t *exec, const cff_index_t *table, uint8_t is_global, uint16_t slot) {
    if (cff_subr_active(exec, is_global, slot)) {
        return CFF_SUBR_RECURSION;
    }
    if (exec->call_depth >= CFF_SUBR_DEPTH_MAX) {
        return CFF_SUBR_DEPTH;
    }
    cff_span_t span = {0, 0};
    cff_rc_t status = cff_index_entry(exec->face, table, (uint32_t)slot, &span);
    if (status != CFF_OK) {
        return status;
    }
    return cff_push_frame(exec, is_global, slot, span);
}

static cff_rc_t cff_op_call(cff_exec_t *exec, uint8_t is_global) {
    if (exec->stack_len < 1u) {
        return CFF_STACK_UNDERFLOW;
    }
    exec->stack_len -= 1u;
    int32_t raw = exec->stack[exec->stack_len];
    if (!cff_fixed_is_whole(raw)) {
        return CFF_BAD_SUBR;
    }
    const cff_index_t *table = (is_global != 0u) ? &exec->face->global_subrs : &exec->face->local_subrs;
    int64_t slot_val = (int64_t)(raw / CFF_FIXED_ONE) + (int64_t)cff_subr_bias(table->count);
    uint16_t slot = 0u;
    if (slot_val < 0 || (uint64_t)slot_val >= (uint64_t)table->count) {
        return CFF_BAD_SUBR;
    }
    if (!cff_narrow_u16((uint64_t)slot_val, &slot)) {
        return CFF_BAD_SUBR;
    }
    return cff_enter_subr(exec, table, is_global, slot);
}

static cff_rc_t cff_op_return(cff_exec_t *exec) {
    if (exec->call_depth == 0u) {
        return CFF_BAD_RETURN;
    }
    exec->call_depth -= 1u;
    exec->current = exec->call_stack[exec->call_depth];
    return CFF_OK;
}

static cff_rc_t cff_dispatch_curves(cff_exec_t *exec, uint8_t opcode) {
    switch (opcode) {
        case CFF_OP_RRCURVETO:
            return cff_op_rrcurveto(exec);
        case CFF_OP_RCURVELINE:
            return cff_op_rcurveline(exec);
        case CFF_OP_RLINECURVE:
            return cff_op_rlinecurve(exec);
        case CFF_OP_VVCURVETO:
        case CFF_OP_HHCURVETO:
            return cff_op_axis_curveto(exec, opcode == CFF_OP_VVCURVETO);
        case CFF_OP_VHCURVETO:
        case CFF_OP_HVCURVETO:
            return cff_op_alt_curveto(exec, opcode == CFF_OP_VHCURVETO);
        default:
            return CFF_BAD_OPERATOR;
    }
}

static cff_rc_t cff_dispatch_more(cff_exec_t *exec, uint8_t opcode) {
    if (opcode == CFF_OP_CALLSUBR || opcode == CFF_OP_CALLGSUBR) {
        return cff_op_call(exec, (opcode == CFF_OP_CALLGSUBR) ? 1u : 0u);
    }
    if (opcode == CFF_OP_RETURN) {
        return cff_op_return(exec);
    }
    if (opcode == CFF_OP_ENDCHAR) {
        return cff_op_endchar(exec);
    }
    return cff_dispatch_curves(exec, opcode);
}

static cff_rc_t cff_dispatch_stem_or_move(cff_exec_t *exec, uint8_t opcode, bool *handled) {
    *handled = true;
    if (opcode == CFF_OP_HSTEM || opcode == CFF_OP_VSTEM || opcode == CFF_OP_HSTEMHM || opcode == CFF_OP_VSTEMHM) {
        return cff_op_stem(exec);
    }
    if (opcode == CFF_OP_HINTMASK || opcode == CFF_OP_CNTRMASK) {
        return cff_op_hintmask(exec);
    }
    if (opcode == CFF_OP_VMOVETO || opcode == CFF_OP_RMOVETO || opcode == CFF_OP_HMOVETO) {
        return cff_op_moveto(exec, opcode);
    }
    *handled = false;
    return CFF_OK;
}

static cff_rc_t cff_dispatch_core(cff_exec_t *exec, uint8_t opcode) {
    bool handled = false;
    cff_rc_t status = cff_dispatch_stem_or_move(exec, opcode, &handled);
    if (handled) {
        return status;
    }
    if (opcode == CFF_OP_RLINETO || opcode == CFF_OP_HLINETO || opcode == CFF_OP_VLINETO) {
        return cff_op_lineto(exec, opcode);
    }
    return cff_dispatch_more(exec, opcode);
}

static cff_rc_t cff_exec_op(cff_exec_t *exec, uint8_t opcode) {
    if (exec->op_count >= CFF_OPS_MAX) {
        return CFF_TOO_MANY_OPS;
    }
    exec->op_count += 1u;
    if (opcode == CFF_OP_ESCAPE) {
        if (exec->current.end - exec->current.cursor < 1u) {
            return CFF_TRUNCATED;
        }
        uint8_t sub_opcode = exec->face->table[exec->current.cursor];
        exec->current.cursor += 1u;
        return cff_op_flex_dispatch(exec, sub_opcode);
    }
    return cff_dispatch_core(exec, opcode);
}

static cff_rc_t cff_exec_loop(cff_exec_t *exec) {
    while (!exec->finished) {
        if (exec->current.cursor >= exec->current.end) {
            return CFF_MISSING_ENDCHAR;
        }
        uint8_t lead = exec->face->table[exec->current.cursor];
        exec->current.cursor += 1u;
        cff_rc_t status = CFF_OK;
        if (lead == CFF_NUM_SHORT || lead >= CFF_NUM_BYTE_FIRST) {
            status = cff_read_cs_num(exec, lead);
        } else {
            status = cff_exec_op(exec, lead);
        }
        if (status != CFF_OK) {
            return status;
        }
    }
    return (exec->outline->count == 0u) ? CFF_EMPTY_GLYPH : CFF_OK;
}

static cff_rc_t cff_run_glyph(const cff_face_t *face, cff_span_t span, cff_outline_t *outline) {
    uint32_t cursor = 0u;
    uint32_t end = 0u;
    if (span.end > CFF_TABLE_MAX || !cff_narrow_u32(span.start, &cursor) || !cff_narrow_u32(span.end, &end)) {
        return CFF_BAD_OFFSET;
    }
    cff_exec_t exec;
    memset(&exec, 0, sizeof exec);
    exec.face = face;
    exec.outline = outline;
    exec.current.is_top = 1u;
    exec.current.cursor = cursor;
    exec.current.end = end;
    cff_rc_t status = cff_exec_loop(&exec);
    if (status != CFF_OK && status != CFF_EMPTY_GLYPH) {
        outline->count = 0u;
    }
    return status;
}

static cff_rc_t cff_outline_check(const cff_face_t *face, uint32_t glyph) {
    if (face == NULL) {
        return CFF_ARG;
    }
    if (!face->opened || face->table == NULL) {
        return CFF_NOT_OPEN;
    }
    return (glyph >= face->charstrings.count) ? CFF_BAD_GLYPH : CFF_OK;
}

cff_rc_t cff_outline(const cff_face_t *face, uint32_t glyph, cff_outline_t *outline) {
    if (outline == NULL) {
        return CFF_ARG;
    }
    outline->count = 0u;
    cff_rc_t status = cff_outline_check(face, glyph);
    if (status != CFF_OK) {
        return status;
    }
    cff_span_t span = {0, 0};
    status = cff_index_entry(face, &face->charstrings, glyph, &span);
    if (status != CFF_OK) {
        return status;
    }
    return cff_run_glyph(face, span, outline);
}
