#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_TESTS_POSTING_VIEW_A1_KIT_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_TESTS_POSTING_VIEW_A1_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"

enum {
    A1_KIND_FAIL_NO_EDIT = SHOW_KIT_COUNT,
    A1_KIND_FAIL_CANCELLED = SHOW_KIT_COUNT + 1,
    A1_KIND_FAIL_CAN_EDIT = SHOW_KIT_COUNT + 2,
    A1_KIND_COUNT = SHOW_KIT_COUNT + 3
};

__attribute__((warn_unused_result)) bool a1_kit_open(posting_view_bench *bench);
void a1_kit_seed_kind(posting_view_bench *bench, uint32_t which);
__attribute__((warn_unused_result)) bool a1_kit_render_reply(posting_view_bench *bench, uint8_t action,
                                                             const unsigned char **tail, uint32_t *tail_bytes);
__attribute__((warn_unused_result)) bool a1_kit_open_show(posting_view_bench *bench, rows_data *data, rows_place *place);
__attribute__((warn_unused_result)) bool a1_kit_call_approve(core_str_t hash, editorial_posting_answered *ans);

#endif
