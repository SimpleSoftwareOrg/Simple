#ifndef LIB_FMT_CFF_SRC_CFF_INTERNAL_H
#define LIB_FMT_CFF_SRC_CFF_INTERNAL_H

#include "lib/fmt/cff/cff.h"

/* Numbers of a DICT and of a charstring begin with the same lead bytes: one byte, two bytes up to 1131 and down to -1131, a short. */
enum {
    CFF_NUM_SHORT = 28,
    CFF_NUM_BYTE_FIRST = 32,
    CFF_NUM_BYTE_ZERO = 139,
    CFF_NUM_BYTE_LAST = 246,
    CFF_NUM_PLUS_FIRST = 247,
    CFF_NUM_PLUS_LAST = 250,
    CFF_NUM_MINUS_FIRST = 251,
    CFF_NUM_MINUS_LAST = 254,
    CFF_NUM_PAIR_STEP = 256,
    CFF_NUM_PAIR_LEAST = 108,
    CFF_NUM_SHORT_SIZE = 2,
    CFF_NUM_LONG_SIZE = 4
};

enum {
    CFF_DICT_KEEP_MAX = 6
};

/* The arguments of a curve: two control points and the end, each with x before y. */
enum {
    CFF_X1,
    CFF_Y1,
    CFF_X2,
    CFF_Y2,
    CFF_X3,
    CFF_Y3,
    CFF_CURVE_COORDS,
    CFF_POINT_COORDS = 2
};

/* Operators of a Type 2 charstring. */
enum {
    CFF_OP_HSTEM = 1,
    CFF_OP_VSTEM = 3,
    CFF_OP_VMOVETO = 4,
    CFF_OP_RLINETO = 5,
    CFF_OP_HLINETO = 6,
    CFF_OP_VLINETO = 7,
    CFF_OP_RRCURVETO = 8,
    CFF_OP_CALLSUBR = 10,
    CFF_OP_RETURN = 11,
    CFF_OP_ESCAPE = 12,
    CFF_OP_ENDCHAR = 14,
    CFF_OP_HSTEMHM = 18,
    CFF_OP_HINTMASK = 19,
    CFF_OP_CNTRMASK = 20,
    CFF_OP_RMOVETO = 21,
    CFF_OP_HMOVETO = 22,
    CFF_OP_VSTEMHM = 23,
    CFF_OP_RCURVELINE = 24,
    CFF_OP_RLINECURVE = 25,
    CFF_OP_VVCURVETO = 26,
    CFF_OP_HHCURVETO = 27,
    CFF_OP_CALLGSUBR = 29,
    CFF_OP_VHCURVETO = 30,
    CFF_OP_HVCURVETO = 31
};

/* 16.16 numbers. */
enum { CFF_FIXED_ONE = 65536 };

typedef struct cff_span_t {
    size_t start;
    size_t end;
} cff_span_t;

typedef struct cff_dict_num_t {
    int32_t int_val;
    bool is_real;
    bool is_zero;
    bool is_one_thousandth;
    uint8_t reserved;
} cff_dict_num_t;

typedef struct cff_dict_stack_t {
    cff_dict_num_t items[CFF_DICT_KEEP_MAX];
    uint32_t count;
} cff_dict_stack_t;

typedef struct cff_real_scan_t {
    bool seen_digit;
    bool seen_dot;
    bool seen_exp;
    bool seen_exp_digit;
    bool seen_nonzero;
    bool other_nonzero;
    bool mant_neg;
    bool exp_neg;
    bool exp_overflow;
    int32_t first_digit;
    int32_t first_pos;
    int32_t frac_digits;
    int32_t exp_mag;
} cff_real_scan_t;

typedef struct cff_top_info_t {
    bool has_charstrings;
    bool has_private;
    bool has_charstring_type;
    bool has_font_matrix;
    size_t charstrings_off;
    size_t private_size;
    size_t private_off;
} cff_top_info_t;

typedef struct cff_priv_info_t {
    bool has_subrs;
    size_t subrs_rel;
} cff_priv_info_t;

typedef struct cff_frame_t {
    uint32_t cursor;
    uint32_t end;
    uint16_t subr_index;
    uint8_t is_top;
    uint8_t is_global;
} cff_frame_t;

typedef struct cff_exec_t {
    const cff_face_t *face;
    cff_outline_t *outline;
    int32_t stack[CFF_STACK_MAX];
    cff_frame_t call_stack[CFF_SUBR_DEPTH_MAX];
    cff_frame_t current;
    uint32_t stack_len;
    uint32_t call_depth;
    uint32_t op_count;
    uint32_t hint_count;
    int32_t cur_x;
    int32_t cur_y;
    bool width_checked;
    bool has_move;
    bool has_mask;
    bool finished;
} cff_exec_t;

__attribute__((warn_unused_result)) bool cff_narrow_u16(uint64_t value, uint16_t *out);
__attribute__((warn_unused_result)) bool cff_narrow_u32(size_t value, uint32_t *out);
__attribute__((warn_unused_result)) uint32_t cff_read_offset_be(const uint8_t *bytes, uint8_t off_size);
__attribute__((warn_unused_result)) int32_t cff_u32_to_i32(uint32_t bits);
__attribute__((warn_unused_result)) int32_t cff_i16_to_fixed(int32_t whole);
__attribute__((warn_unused_result)) bool cff_add_i32(int32_t left, int32_t right, int32_t *out);
__attribute__((warn_unused_result)) int32_t cff_round_to_256th(int32_t value);
__attribute__((warn_unused_result)) bool cff_fixed_is_whole(int32_t value);
__attribute__((warn_unused_result)) uint64_t cff_abs_diff_i32(int32_t end_val, int32_t start_val);

__attribute__((warn_unused_result)) cff_rc_t cff_index_parse(const uint8_t *table, size_t length, size_t start, cff_index_t *out);
__attribute__((warn_unused_result)) cff_rc_t cff_index_entry(const cff_face_t *face, const cff_index_t *index, uint32_t slot, cff_span_t *out);

__attribute__((warn_unused_result)) cff_rc_t cff_dict_read_num(const uint8_t *bytes, size_t end, size_t *cursor, cff_dict_num_t *out);
__attribute__((warn_unused_result)) cff_rc_t cff_dict_parse_top(const uint8_t *bytes, cff_span_t span, cff_top_info_t *info);
__attribute__((warn_unused_result)) cff_rc_t cff_dict_parse_private(const uint8_t *bytes, cff_span_t span, cff_priv_info_t *info);

__attribute__((warn_unused_result)) cff_rc_t cff_emit_move(cff_exec_t *exec, int32_t point_x, int32_t point_y);
__attribute__((warn_unused_result)) cff_rc_t cff_emit_line(cff_exec_t *exec, int32_t point_x, int32_t point_y);
__attribute__((warn_unused_result)) cff_rc_t cff_emit_curve(cff_exec_t *exec, const int32_t coords[6]);
__attribute__((warn_unused_result)) cff_rc_t cff_step_curve_deltas(cff_exec_t *exec, const int32_t deltas[6]);
__attribute__((warn_unused_result)) cff_rc_t cff_advance_and_line(cff_exec_t *exec, int32_t delta_x, int32_t delta_y);

__attribute__((warn_unused_result)) cff_rc_t cff_op_moveto(cff_exec_t *exec, uint8_t opcode);
__attribute__((warn_unused_result)) cff_rc_t cff_op_lineto(cff_exec_t *exec, uint8_t opcode);
__attribute__((warn_unused_result)) cff_rc_t cff_op_rrcurveto(cff_exec_t *exec);
__attribute__((warn_unused_result)) cff_rc_t cff_op_rcurveline(cff_exec_t *exec);
__attribute__((warn_unused_result)) cff_rc_t cff_op_rlinecurve(cff_exec_t *exec);
__attribute__((warn_unused_result)) cff_rc_t cff_op_axis_curveto(cff_exec_t *exec, bool vertical_axis);
__attribute__((warn_unused_result)) cff_rc_t cff_op_alt_curveto(cff_exec_t *exec, bool vertical_first);

__attribute__((warn_unused_result)) cff_rc_t cff_op_stem(cff_exec_t *exec);
__attribute__((warn_unused_result)) cff_rc_t cff_op_hintmask(cff_exec_t *exec);
__attribute__((warn_unused_result)) cff_rc_t cff_op_endchar(cff_exec_t *exec);
__attribute__((warn_unused_result)) cff_rc_t cff_op_flex_dispatch(cff_exec_t *exec, uint8_t sub_opcode);

#endif
