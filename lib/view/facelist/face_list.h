#ifndef LIB_VIEW_FACELIST_FACE_LIST_H
#define LIB_VIEW_FACELIST_FACE_LIST_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/rows/rows.h"

enum {
    FACE_LIST_ROOM_LEAST = 200,
    FACE_LIST_WIDE_FROM = 600,
    FACE_LIST_SPARE = 24,
    FACE_LIST_BAR = 16,
    FACE_LIST_GAP = 8,
    FACE_LIST_COLUMNS_MAX = 6,
    FACE_LIST_LINES_MAX = 2,
    FACE_LIST_PARTS_MAX = 25,
    FACE_LIST_KEPT_MAX = 3000
};

typedef enum {
    FACE_LIST_MADE = 0,
    FACE_LIST_WRONG_ASK,
    FACE_LIST_UNTOLD,
    FACE_LIST_NO_COLUMN,
    FACE_LIST_NO_LINK,
    FACE_LIST_NO_ID,
    FACE_LIST_TOO_LONG
} face_list_fault;

typedef struct face_list_ask {
    const rows_table *table;
    core_str_t name;
    core_str_t read;
    core_str_t arguments;
    core_str_t title;
    core_str_t icon;
    const char *opens;
    uint32_t room;
    uint32_t rows;
    uint32_t classes_left_out;
    uint8_t reserved[4];
} face_list_ask;

typedef struct face_list_column {
    const rows_field *field;
    uint32_t pixels;
    uint8_t weight;
    uint8_t reserved[3];
} face_list_column;

typedef struct face_list_plan {
    face_list_column columns[FACE_LIST_COLUMNS_MAX];
    uint32_t count;
    uint32_t dropped;
    bool wide;
    uint8_t reserved[7];
} face_list_plan;

__attribute__((warn_unused_result)) face_list_fault face_list_planned(const face_list_ask *ask, face_list_plan *plan);
__attribute__((warn_unused_result)) face_list_fault face_list_write(const face_list_ask *ask, core_buf_t *out);

#endif
