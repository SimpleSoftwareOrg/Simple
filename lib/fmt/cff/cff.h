#ifndef LIB_FMT_CFF_CFF_H
#define LIB_FMT_CFF_CFF_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    CFF_TABLE_MAX = 4194304,
    CFF_GLYPHS_MAX = 65535,
    CFF_STEPS_MAX = 1024,
    CFF_STACK_MAX = 48,
    CFF_SUBR_DEPTH_MAX = 10,
    CFF_OPS_MAX = 65536,
    CFF_HINTS_MAX = 96
};

typedef enum cff_rc_t {
    CFF_OK = 0,
    CFF_EMPTY_GLYPH = 1,
    CFF_ARG = 2,
    CFF_NOT_OPEN = 3,
    CFF_TABLE_TOO_LARGE = 4,
    CFF_TRUNCATED = 5,
    CFF_BAD_VERSION = 6,
    CFF_BAD_HEADER = 7,
    CFF_BAD_OFF_SIZE = 8,
    CFF_BAD_INDEX = 9,
    CFF_BAD_FONT_COUNT = 10,
    CFF_BAD_DICT = 11,
    CFF_CID_FONT = 12,
    CFF_BAD_CHARSTRING_TYPE = 13,
    CFF_BAD_FONT_MATRIX = 14,
    CFF_MISSING_CHARSTRINGS = 15,
    CFF_MISSING_PRIVATE = 16,
    CFF_DUPLICATE_PRIVATE = 17,
    CFF_BAD_OFFSET = 18,
    CFF_TOO_MANY_GLYPHS = 19,
    CFF_BAD_GLYPH = 20,
    CFF_STACK_OVERFLOW = 21,
    CFF_STACK_UNDERFLOW = 22,
    CFF_BAD_OPERATOR = 23,
    CFF_BAD_CHARSTRING = 24,
    CFF_SEAC_REFUSED = 25,
    CFF_BAD_SUBR = 26,
    CFF_SUBR_DEPTH = 27,
    CFF_SUBR_RECURSION = 28,
    CFF_BAD_RETURN = 29,
    CFF_TOO_MANY_OPS = 30,
    CFF_TOO_MANY_STEPS = 31,
    CFF_TOO_MANY_HINTS = 32,
    CFF_COORD_OVERFLOW = 33,
    CFF_MISSING_ENDCHAR = 34
} cff_rc_t;

typedef enum cff_step_kind_t {
    CFF_STEP_MOVE = 0,
    CFF_STEP_LINE = 1,
    CFF_STEP_CURVE = 2
} cff_step_kind_t;

typedef struct cff_point_t {
    int32_t coord_x;
    int32_t coord_y;
} cff_point_t;

typedef struct cff_step_t {
    cff_step_kind_t kind;
    cff_point_t points[3];
} cff_step_t;

typedef struct cff_outline_t {
    uint32_t count;
    cff_step_t steps[CFF_STEPS_MAX];
} cff_outline_t;

typedef struct cff_index_t {
    uint32_t count;
    uint8_t off_size;
    size_t offsets_pos;
    size_t data_pos;
    size_t data_end;
} cff_index_t;

typedef struct cff_face_t {
    bool opened;
    const uint8_t *table;
    size_t length;
    size_t payload_pos;
    cff_index_t global_subrs;
    cff_index_t charstrings;
    cff_index_t local_subrs;
} cff_face_t;

__attribute__((warn_unused_result)) int32_t cff_subr_bias(uint32_t count);

__attribute__((warn_unused_result)) cff_rc_t cff_open(cff_face_t *face, const uint8_t *table, size_t length);

__attribute__((warn_unused_result)) cff_rc_t cff_outline(const cff_face_t *face, uint32_t glyph, cff_outline_t *outline);

#endif
