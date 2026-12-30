#include "lib/base/core/bytes.h"
#include "lib/fmt/cff/src/cff_internal.h"

#include <string.h>

enum {
    CFF_DICT_EXP_LIMIT = 100000,
    CFF_DICT_ESC = 12,
    CFF_DICT_SHORT_INT = 28,
    CFF_DICT_LONG_INT = 29,
    CFF_DICT_REAL = 30,
    CFF_TOP_CHARSTRINGS = 17,
    CFF_TOP_PRIVATE = 18,
    CFF_TOP_CHARSTRING_TYPE = 6,
    CFF_TOP_FONT_MATRIX = 7,
    CFF_TOP_ROS = 30,
    CFF_TOP_FD_ARRAY = 36,
    CFF_TOP_FD_SELECT = 37,
    CFF_PRIV_SUBRS = 19,
    CFF_PRIV_FORBIDDEN_PRIVATE = 18
};

typedef struct cff_dict_reader_t {
    const uint8_t *bytes;
    size_t end;
    size_t cursor;
} cff_dict_reader_t;

typedef cff_rc_t (*cff_dict_op_fn)(bool escaped, uint8_t opcode, const cff_dict_stack_t *stack, void *context);

static void cff_real_exp_digit(cff_real_scan_t *scan, int32_t digit) {
    scan->seen_exp_digit = true;
    if (scan->exp_mag < CFF_DICT_EXP_LIMIT) {
        scan->exp_mag = scan->exp_mag * 10 + digit;
    } else {
        scan->exp_overflow = true;
    }
}

static void cff_real_leading_digit(cff_real_scan_t *scan, int32_t digit) {
    if (scan->seen_dot) {
        if (scan->frac_digits < CFF_DICT_EXP_LIMIT) {
            scan->frac_digits += 1;
        } else {
            scan->exp_overflow = true;
        }
    }
    if (digit != 0) {
        scan->seen_nonzero = true;
        scan->first_digit = digit;
        scan->first_pos = scan->seen_dot ? -scan->frac_digits : 0;
    }
}

static void cff_real_after_nonzero(cff_real_scan_t *scan, int32_t digit) {
    if (digit != 0) {
        scan->other_nonzero = true;
    }
    if (!scan->seen_dot) {
        if (scan->first_pos < CFF_DICT_EXP_LIMIT) {
            scan->first_pos += 1;
        } else {
            scan->exp_overflow = true;
        }
    }
}

static void cff_real_digit(cff_real_scan_t *scan, int32_t digit) {
    scan->seen_digit = true;
    if (scan->seen_exp) {
        cff_real_exp_digit(scan, digit);
        return;
    }
    if (!scan->seen_nonzero) {
        cff_real_leading_digit(scan, digit);
        return;
    }
    cff_real_after_nonzero(scan, digit);
}

static cff_rc_t cff_real_exp_mark(cff_real_scan_t *scan, uint32_t nibble) {
    if (!scan->seen_digit || scan->seen_exp) {
        return CFF_BAD_DICT;
    }
    scan->seen_exp = true;
    scan->exp_neg = (nibble == 0x0Cu);
    return CFF_OK;
}

static cff_rc_t cff_real_minus(cff_real_scan_t *scan) {
    if (scan->seen_digit || scan->seen_dot || scan->seen_exp || scan->mant_neg) {
        return CFF_BAD_DICT;
    }
    scan->mant_neg = true;
    return CFF_OK;
}

static cff_rc_t cff_real_symbol(cff_real_scan_t *scan, uint32_t nibble) {
    if (nibble == 0x0Au) {
        if (scan->seen_dot || scan->seen_exp) {
            return CFF_BAD_DICT;
        }
        scan->seen_dot = true;
        return CFF_OK;
    }
    if (nibble == 0x0Bu || nibble == 0x0Cu) {
        return cff_real_exp_mark(scan, nibble);
    }
    if (nibble == 0x0Eu) {
        return cff_real_minus(scan);
    }
    return CFF_BAD_DICT;
}

static cff_rc_t cff_real_nibble(cff_real_scan_t *scan, uint32_t nibble) {
    if (nibble <= 9u) {
        cff_real_digit(scan, (int32_t)nibble);
        return CFF_OK;
    }
    return cff_real_symbol(scan, nibble);
}

static cff_rc_t cff_real_finish(const cff_real_scan_t *scan, cff_dict_num_t *out) {
    if (!scan->seen_digit || (scan->seen_exp && !scan->seen_exp_digit)) {
        return CFF_BAD_DICT;
    }
    out->is_real = true;
    out->int_val = 0;
    out->is_zero = !scan->seen_nonzero;
    out->is_one_thousandth = false;
    bool candidate = !scan->mant_neg && scan->seen_nonzero && scan->first_digit == 1;
    if (candidate && !scan->other_nonzero && !scan->exp_overflow) {
        int32_t signed_exp = scan->exp_neg ? -scan->exp_mag : scan->exp_mag;
        out->is_one_thousandth = (scan->first_pos + signed_exp == -3);
    }
    return CFF_OK;
}

static cff_rc_t cff_real_step_byte(cff_real_scan_t *scan, uint8_t pair, bool *done) {
    uint32_t high = (uint32_t)pair >> 4u;
    uint32_t low = (uint32_t)pair & 0x0Fu;
    if (high == 0x0Fu) {
        *done = true;
        return (low == 0x0Fu) ? CFF_OK : CFF_BAD_DICT;
    }
    cff_rc_t status = cff_real_nibble(scan, high);
    if (status != CFF_OK) {
        return status;
    }
    if (low == 0x0Fu) {
        *done = true;
        return CFF_OK;
    }
    return cff_real_nibble(scan, low);
}

static cff_rc_t cff_dict_read_real(cff_dict_reader_t *reader, cff_dict_num_t *out) {
    cff_real_scan_t scan;
    memset(&scan, 0, sizeof scan);
    while (reader->cursor < reader->end) {
        uint8_t pair = reader->bytes[reader->cursor];
        reader->cursor += 1u;
        bool done = false;
        cff_rc_t status = cff_real_step_byte(&scan, pair, &done);
        if (status != CFF_OK) {
            return status;
        }
        if (done) {
            return cff_real_finish(&scan, out);
        }
    }
    return CFF_BAD_DICT;
}

static cff_rc_t cff_dict_set_int(cff_dict_num_t *out, int32_t value) {
    out->is_real = false;
    out->int_val = value;
    out->is_zero = (value == 0);
    out->is_one_thousandth = false;
    return CFF_OK;
}

static cff_rc_t cff_dict_read_large_int(cff_dict_reader_t *reader, uint8_t lead, cff_dict_num_t *out) {
    size_t remain = reader->end - reader->cursor;
    if (lead == CFF_DICT_SHORT_INT) {
        if (remain < 2u) {
            return CFF_BAD_DICT;
        }
        uint32_t raw = (uint32_t)core_load_be16(reader->bytes + reader->cursor);
        reader->cursor += 2u;
        uint32_t extended = (raw >= 0x8000u) ? (raw | 0xFFFF0000u) : raw;
        return cff_dict_set_int(out, cff_u32_to_i32(extended));
    }
    if (remain < 4u) {
        return CFF_BAD_DICT;
    }
    uint32_t raw = core_load_be32(reader->bytes + reader->cursor);
    reader->cursor += 4u;
    return cff_dict_set_int(out, cff_u32_to_i32(raw));
}

static cff_rc_t cff_dict_read_two_byte(cff_dict_reader_t *reader, uint8_t lead, cff_dict_num_t *out) {
    if (reader->end - reader->cursor < 1u) {
        return CFF_BAD_DICT;
    }
    int32_t extra = (int32_t)reader->bytes[reader->cursor];
    reader->cursor += 1u;
    if (lead <= 250u) {
        return cff_dict_set_int(out, ((int32_t)lead - 247) * 256 + extra + 108);
    }
    return cff_dict_set_int(out, -((int32_t)lead - 251) * 256 - extra - 108);
}

static cff_rc_t cff_dict_next_num(cff_dict_reader_t *reader, cff_dict_num_t *out) {
    uint8_t lead = reader->bytes[reader->cursor];
    reader->cursor += 1u;
    if (lead == CFF_DICT_SHORT_INT || lead == CFF_DICT_LONG_INT) {
        return cff_dict_read_large_int(reader, lead, out);
    }
    if (lead == CFF_DICT_REAL) {
        return cff_dict_read_real(reader, out);
    }
    if (lead >= 32u && lead <= 246u) {
        return cff_dict_set_int(out, (int32_t)lead - 139);
    }
    if (lead >= 247u && lead <= 254u) {
        return cff_dict_read_two_byte(reader, lead, out);
    }
    return CFF_BAD_DICT;
}

cff_rc_t cff_dict_read_num(const uint8_t *bytes, size_t end, size_t *cursor, cff_dict_num_t *out) {
    cff_dict_reader_t reader = {bytes, end, *cursor};
    cff_rc_t status = cff_dict_next_num(&reader, out);
    *cursor = reader.cursor;
    return status;
}

static cff_rc_t cff_top_font_matrix(const cff_dict_stack_t *stack, cff_top_info_t *info) {
    if (info->has_font_matrix || stack->count != 6u) {
        return CFF_BAD_DICT;
    }
    info->has_font_matrix = true;
    bool scale_ok = stack->items[0].is_one_thousandth && stack->items[3].is_one_thousandth;
    bool zero_ok = stack->items[1].is_zero && stack->items[2].is_zero &&
                   stack->items[4].is_zero && stack->items[5].is_zero;
    return (scale_ok && zero_ok) ? CFF_OK : CFF_BAD_FONT_MATRIX;
}

static cff_rc_t cff_top_charstring_type(const cff_dict_stack_t *stack, cff_top_info_t *info) {
    if (info->has_charstring_type || stack->count != 1u || stack->items[0].is_real) {
        return CFF_BAD_DICT;
    }
    info->has_charstring_type = true;
    return (stack->items[0].int_val == 2) ? CFF_OK : CFF_BAD_CHARSTRING_TYPE;
}

static cff_rc_t cff_top_charstrings(const cff_dict_stack_t *stack, cff_top_info_t *info) {
    if (info->has_charstrings || stack->count != 1u || stack->items[0].is_real) {
        return CFF_BAD_DICT;
    }
    if (stack->items[0].int_val < 0) {
        return CFF_BAD_OFFSET;
    }
    info->has_charstrings = true;
    info->charstrings_off = (size_t)stack->items[0].int_val;
    return CFF_OK;
}

static cff_rc_t cff_top_private(const cff_dict_stack_t *stack, cff_top_info_t *info) {
    if (info->has_private) {
        return CFF_DUPLICATE_PRIVATE;
    }
    if (stack->count != 2u || stack->items[0].is_real || stack->items[1].is_real) {
        return CFF_BAD_DICT;
    }
    if (stack->items[0].int_val < 0 || stack->items[1].int_val < 0) {
        return CFF_BAD_OFFSET;
    }
    info->has_private = true;
    info->private_size = (size_t)stack->items[0].int_val;
    info->private_off = (size_t)stack->items[1].int_val;
    return CFF_OK;
}

static cff_rc_t cff_top_handle_esc(uint8_t opcode, const cff_dict_stack_t *stack, cff_top_info_t *info) {
    if (opcode == CFF_TOP_ROS || opcode == CFF_TOP_FD_ARRAY || opcode == CFF_TOP_FD_SELECT) {
        return CFF_CID_FONT;
    }
    if (opcode == CFF_TOP_CHARSTRING_TYPE) {
        return cff_top_charstring_type(stack, info);
    }
    if (opcode == CFF_TOP_FONT_MATRIX) {
        return cff_top_font_matrix(stack, info);
    }
    return CFF_OK;
}

static cff_rc_t cff_top_handle(bool escaped, uint8_t opcode, const cff_dict_stack_t *stack, void *context) {
    cff_top_info_t *info = context;
    if (escaped) {
        return cff_top_handle_esc(opcode, stack, info);
    }
    if (opcode == CFF_TOP_CHARSTRINGS) {
        return cff_top_charstrings(stack, info);
    }
    if (opcode == CFF_TOP_PRIVATE) {
        return cff_top_private(stack, info);
    }
    return CFF_OK;
}

static cff_rc_t cff_priv_subrs(const cff_dict_stack_t *stack, cff_priv_info_t *info) {
    if (info->has_subrs || stack->count != 1u || stack->items[0].is_real) {
        return CFF_BAD_DICT;
    }
    if (stack->items[0].int_val < 0) {
        return CFF_BAD_OFFSET;
    }
    info->has_subrs = true;
    info->subrs_rel = (size_t)stack->items[0].int_val;
    return CFF_OK;
}

static cff_rc_t cff_priv_handle(bool escaped, uint8_t opcode, const cff_dict_stack_t *stack, void *context) {
    if (escaped) {
        return CFF_OK;
    }
    if (opcode == CFF_PRIV_FORBIDDEN_PRIVATE) {
        return CFF_BAD_DICT;
    }
    if (opcode == CFF_PRIV_SUBRS) {
        return cff_priv_subrs(stack, context);
    }
    return CFF_OK;
}

static cff_rc_t cff_dict_step_push(cff_dict_reader_t *reader, cff_dict_stack_t *stack) {
    if (stack->count >= CFF_STACK_MAX) {
        return CFF_BAD_DICT;
    }
    cff_dict_num_t parsed;
    memset(&parsed, 0, sizeof parsed);
    cff_rc_t status = cff_dict_next_num(reader, &parsed);
    if (status == CFF_OK) {
        if (stack->count < CFF_DICT_KEEP_MAX) {
            stack->items[stack->count] = parsed;
        }
        stack->count += 1u;
    }
    return status;
}

static cff_rc_t cff_dict_step_op(cff_dict_reader_t *reader, cff_dict_op_fn handler,
                                 cff_dict_stack_t *stack, void *context) {
    uint8_t first = reader->bytes[reader->cursor];
    reader->cursor += 1u;
    bool escaped = (first == CFF_DICT_ESC);
    uint8_t opcode = first;
    if (escaped) {
        if (reader->end - reader->cursor < 1u) {
            return CFF_BAD_DICT;
        }
        opcode = reader->bytes[reader->cursor];
        reader->cursor += 1u;
    }
    cff_rc_t status = handler(escaped, opcode, stack, context);
    stack->count = 0u;
    return status;
}

static cff_rc_t cff_dict_walk(const uint8_t *bytes, cff_span_t span, cff_dict_op_fn handler, void *context) {
    cff_dict_stack_t stack;
    memset(&stack, 0, sizeof stack);
    cff_dict_reader_t reader = {bytes, span.end, span.start};
    while (reader.cursor < reader.end) {
        cff_rc_t status = CFF_OK;
        if (reader.bytes[reader.cursor] <= 21u) {
            status = cff_dict_step_op(&reader, handler, &stack, context);
        } else {
            status = cff_dict_step_push(&reader, &stack);
        }
        if (status != CFF_OK) {
            return status;
        }
    }
    return (stack.count == 0u) ? CFF_OK : CFF_BAD_DICT;
}

cff_rc_t cff_dict_parse_top(const uint8_t *bytes, cff_span_t span, cff_top_info_t *info) {
    return cff_dict_walk(bytes, span, cff_top_handle, info);
}

cff_rc_t cff_dict_parse_private(const uint8_t *bytes, cff_span_t span, cff_priv_info_t *info) {
    return cff_dict_walk(bytes, span, cff_priv_handle, info);
}
