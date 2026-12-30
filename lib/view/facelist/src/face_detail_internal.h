#ifndef LIB_VIEW_FACELIST_SRC_FACE_DETAIL_INTERNAL_H
#define LIB_VIEW_FACELIST_SRC_FACE_DETAIL_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/facelist/face_detail.h"
#include "lib/view/facelist/src/face_list_internal.h"

enum {
    FACE_DETAIL_PICK_MAX = FACE_LIST_TOP_MAX + FACE_LIST_LINES_MAX,
    FACE_DETAIL_RANKS = 3
};

typedef struct face_detail_list_pick {
    const rows_field *columns[FACE_DETAIL_PICK_MAX];
    const rows_list *list;
    const rows_field *link;
    uint32_t top_count;
    uint32_t below_count;
    uint32_t count;
    bool open;
    bool has_right;
    uint8_t reserved[2];
} face_detail_list_pick;

typedef struct face_detail_summary {
    face_detail_plan facts;
    uint32_t lists_shown;
    uint8_t reserved[4];
} face_detail_summary;

__attribute__((warn_unused_result)) face_list_meta face_detail_ask_meta(const face_detail_ask *ask);
__attribute__((warn_unused_result)) face_list_fault face_detail_build_summary(const face_detail_ask *ask, face_detail_summary *summary);
void face_detail_pick_list(const face_detail_ask *ask, uint32_t list_index, face_detail_list_pick *pick);
__attribute__((warn_unused_result)) face_list_fault face_detail_emit(const face_detail_ask *ask, const face_detail_summary *summary, core_buf_t *out,
                                                                     size_t start);

#endif
