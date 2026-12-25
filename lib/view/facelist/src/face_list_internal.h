#ifndef LIB_VIEW_FACELIST_SRC_FACE_LIST_INTERNAL_H
#define LIB_VIEW_FACELIST_SRC_FACE_LIST_INTERNAL_H

#include "lib/fmt/jw/jw.h"
#include "lib/view/facelist/face_list.h"

enum {
    FACE_LIST_ROWS_MAX = 40,
    FACE_LIST_NAME_MAX = 32,
    FACE_LIST_CLASS_BITS = 32,
    FACE_LIST_ARROW_WEIGHT = 2,
    FACE_LIST_INSET = 32,
    FACE_LIST_STEP_ONE = 600,
    FACE_LIST_STEP_TWO = 768,
    FACE_LIST_STEP_THREE = 960,
    FACE_LIST_STEP_FOUR = 1200,
    FACE_LIST_TOP_MAX = 2,
    FACE_LIST_ARGS_DEPTH = 8,
    FACE_LIST_ARGS_SCRATCH = 128,
    FACE_LIST_PATH_MAX = 48
};

uint32_t face_list_least(uint8_t kind);
uint8_t face_list_weight(uint8_t kind);
bool face_list_has_right(const face_list_plan *plan);
face_list_fault face_list_write_args(json_writer_t *writer, core_str_t arguments);

#endif
