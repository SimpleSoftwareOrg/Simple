#ifndef LIB_VIEW_FACELIST_SRC_FACE_LIST_CLEAN_H
#define LIB_VIEW_FACELIST_SRC_FACE_LIST_CLEAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    FACE_LIST_SPACE_BYTE = 0x20,
    FACE_LIST_DELETE_BYTE = 0x7F,
    FACE_LIST_CTRL_FIRST = 0x80,
    FACE_LIST_CTRL_LAST = 0x9F,
    FACE_LIST_ELLIPSIS_CODE = 0x2026
};

typedef enum face_list_kind {
    FACE_LIST_LEFT_OUT = 0,
    FACE_LIST_SPACE = 1,
    FACE_LIST_SEEN = 2,
    FACE_LIST_QUOTE = 3,
    FACE_LIST_BROKEN = 4
} face_list_kind;

typedef struct face_list_sign {
    core_str_t bytes;
    uint32_t code;
    face_list_kind kind;
} face_list_sign;

__attribute__((warn_unused_result)) face_list_sign face_list_read_sign(core_str_t text, size_t place, bool keep_marks);
__attribute__((warn_unused_result)) bool face_list_sign_joins(uint32_t prev_code, face_list_sign sign, bool flag_odd);
__attribute__((warn_unused_result)) bool face_list_sign_is_flag(uint32_t code);

#endif
