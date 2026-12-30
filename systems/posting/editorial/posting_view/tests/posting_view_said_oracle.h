#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_TESTS_POSTING_VIEW_SAID_ORACLE_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_TESTS_POSTING_VIEW_SAID_ORACLE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

typedef struct view_said_row_info {
    call_reply fixed;
    const unsigned char *tail;
    uint32_t tail_bytes;
    rows_place place;
    const json_value_t *root;
    const json_value_t *notes;
    const json_value_t *places;
    const json_value_t *pics;
    uint64_t unread;
    uint64_t can_approve;
} view_said_row_info;

enum { VIEW_SAID_RULE_COUNT = 46 };

__attribute__((warn_unused_result)) bool view_said_oracle_render(posting_view_bench *bench, core_arena_t *arena, view_said_row_info *info);
__attribute__((warn_unused_result)) core_str_t view_said_oracle_cell(const view_said_row_info *info, const char *name);
__attribute__((warn_unused_result)) uint64_t view_said_oracle_rest_places(const view_said_row_info *info);
__attribute__((warn_unused_result)) bool view_said_oracle_has_note(const view_said_row_info *info, const char *want_id, const char *want_text);
__attribute__((warn_unused_result)) bool view_said_oracle_has_note_prefix(const view_said_row_info *info, const char *want_id, const char *prefix);
__attribute__((warn_unused_result)) bool view_said_oracle_places_clean(const view_said_row_info *info);
__attribute__((warn_unused_result)) bool view_said_oracle_verify(posting_view_bench *bench, uint64_t *mask_inout, const char **why_out);
__attribute__((warn_unused_result)) uint32_t view_said_oracle_count_bits(uint64_t mask);
__attribute__((warn_unused_result)) const char *view_said_oracle_rule(uint32_t index);
__attribute__((warn_unused_result)) bool view_said_or_match_part(const view_said_row_info *info, core_str_t line);
__attribute__((warn_unused_result)) bool view_said_or_match_fact(const view_said_row_info *info, core_str_t line);
__attribute__((warn_unused_result)) bool view_said_or_starts(core_str_t text, const char *prefix);
__attribute__((warn_unused_result)) bool view_said_or_eq(core_str_t text, const char *word);
__attribute__((warn_unused_result)) uint64_t view_said_or_parse_u64(core_str_t text, bool *valid);

#endif
