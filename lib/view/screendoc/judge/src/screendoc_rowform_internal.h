#ifndef LIB_VIEW_SCREENDOC_JUDGE_SRC_SCREENDOC_ROWFORM_INTERNAL_H
#define LIB_VIEW_SCREENDOC_JUDGE_SRC_SCREENDOC_ROWFORM_INTERNAL_H

#include "lib/view/screendoc/judge/screendoc_judge.h"

enum {
    ROWFORM_CAP_OVER = SCREENDOC_PAYLOAD_MAX + 1u,
    ROWFORM_MASK_BITS = 32u,
    ROWFORM_MEMBER_OVERHEAD = 4u
};

__attribute__((warn_unused_result)) uint64_t rowform_add_sat(uint64_t left, uint64_t right);
__attribute__((warn_unused_result)) uint64_t rowform_list_entry_bytes(const screendoc_judge *judge, const screendoc_part *button, core_str_t path);

#endif
