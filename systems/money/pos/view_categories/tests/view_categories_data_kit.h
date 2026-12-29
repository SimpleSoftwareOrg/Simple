#ifndef SYSTEMS_MONEY_POS_VIEW_CATEGORIES_TESTS_VIEW_CATEGORIES_DATA_KIT_H
#define SYSTEMS_MONEY_POS_VIEW_CATEGORIES_TESTS_VIEW_CATEGORIES_DATA_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/rows/rows.h"
#include "systems/money/pos/view_categories/tests/view_categories_bench.h"

static const uint64_t VC_PAGE_CONN = 13835058055282163719u;
static const uint64_t VC_TEXT_CONN = 9223372036854775815u;

typedef struct vc_data_reply {
    call_reply fixed;
    rows_data data;
    unsigned char tail[VC_DIRECT_BYTES];
} vc_data_reply;

__attribute__((warn_unused_result)) pos_answered_categories vc_data_answered(uint16_t tool, uint8_t outcome, uint64_t conn);
__attribute__((warn_unused_result)) bool vc_data_call(const pos_answered_categories *answered, const char *tail, vc_data_reply *reply);
__attribute__((warn_unused_result)) bool vc_data_open_list(vc_data_reply *reply);
__attribute__((warn_unused_result)) bool vc_data_direct_call(const vc_direct_input *input, vc_data_reply *reply);
__attribute__((warn_unused_result)) uint32_t vc_data_row_count(const rows_data *data);
__attribute__((warn_unused_result)) bool vc_data_find_id(const rows_data *data, const char *wanted, rows_place *found);
__attribute__((warn_unused_result)) core_str_t vc_data_cell(const rows_data *data, rows_place place, const char *name, char digits[ROWS_DIGITS_BYTES]);
__attribute__((warn_unused_result)) bool vc_data_cell_eq(const rows_data *data, rows_place place, const char *name, const char *expected);
__attribute__((warn_unused_result)) bool vc_data_has_cell(const rows_data *data, rows_place place, const char *name);
__attribute__((warn_unused_result)) bool vc_data_has_bytes(const unsigned char *haystack, uint32_t length, const char *needle);
__attribute__((warn_unused_result)) bool vc_data_has_u32_le(const unsigned char *haystack, uint32_t length, uint32_t value);
__attribute__((warn_unused_result)) bool vc_data_write_row_json(const rows_data *data, rows_place place, core_buf_t *buffer);
__attribute__((warn_unused_result)) bool vc_data_parse_json(core_str_t json, core_arena_t *arena, const json_value_t **root);

#endif
