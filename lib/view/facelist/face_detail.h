#ifndef LIB_VIEW_FACELIST_FACE_DETAIL_H
#define LIB_VIEW_FACELIST_FACE_DETAIL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/facelist/face_list.h"
#include "lib/view/rows/rows.h"

enum {
    FACE_DETAIL_FACTS_MAX = 12,
    FACE_DETAIL_LISTS_MAX = 3,
    FACE_DETAIL_PARTS_MAX = 80,
    FACE_DETAIL_KEPT_MAX = 9000,
    FACE_DETAIL_NAME_BYTES = 159
};

typedef struct face_detail_list {
    const char *name;
    core_str_t title;
    const char *opens;
} face_detail_list;

typedef struct face_detail_ask {
    const rows_table *table;
    core_str_t name;
    core_str_t read;
    core_str_t arguments;
    core_str_t title;
    core_str_t icon;
    const char *headline;
    const face_detail_list *lists;
    uint32_t list_count;
    uint32_t classes_left_out;
} face_detail_ask;

typedef struct face_detail_plan {
    const rows_field *facts[FACE_DETAIL_FACTS_MAX];
    uint32_t count;
    uint32_t dropped;
} face_detail_plan;

__attribute__((warn_unused_result)) face_list_fault face_detail_planned(const face_detail_ask *ask, face_detail_plan *plan);
__attribute__((warn_unused_result)) face_list_fault face_detail_write(const face_detail_ask *ask, core_buf_t *out);
__attribute__((warn_unused_result)) bool face_detail_name(const face_detail_ask *ask, const rows_data *data, core_buf_t *out);

#endif
