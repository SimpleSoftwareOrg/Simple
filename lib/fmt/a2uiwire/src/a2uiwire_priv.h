#ifndef LIB_FMT_A2UIWIRE_PRIV_H
#define LIB_FMT_A2UIWIRE_PRIV_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/a2uiwire/a2uiwire.h"

typedef struct in_ctx_t {
    jpull_t *pull;
    a2ui_in_event_t *out;
    core_str_t line;
} in_ctx_t;

typedef struct str_slot_t {
    char *dst;
    size_t cap;
    size_t *out_len;
    bool *truncated;
    bool allow_trunc;
} str_slot_t;

__attribute__((warn_unused_result)) bool a2ui_pull_start(a2ui_scratch_t *scratch, core_str_t text);
void a2ui_press_find(a2ui_scratch_t *scratch, core_str_t line, a2ui_action_t *action);
__attribute__((warn_unused_result)) bool a2ui_check_utf8(core_str_t text, uint64_t *bad_offset);
__attribute__((warn_unused_result)) bool a2ui_str_eq_cstr(core_str_t text, const char *literal);
__attribute__((warn_unused_result)) bool a2ui_fail_event(a2ui_in_event_t *out, a2ui_in_reason_t reason, uint64_t offset);
__attribute__((warn_unused_result)) a2ui_in_reason_t a2ui_map_pull_error(jpull_err_t err);
__attribute__((warn_unused_result)) bool a2ui_fail_from_tok(a2ui_in_event_t *out, const jpull_tok_t *tok);
__attribute__((warn_unused_result)) bool a2ui_copy_slot(in_ctx_t *ctx, const str_slot_t *slot, const jpull_tok_t *tok);
__attribute__((warn_unused_result)) bool a2ui_copy_trunc_slot(in_ctx_t *ctx, const str_slot_t *slot, const jpull_tok_t *tok);
__attribute__((warn_unused_result)) bool a2ui_skip_nested(in_ctx_t *ctx, size_t *end_offset);
__attribute__((warn_unused_result)) bool a2ui_skip_value(in_ctx_t *ctx, const jpull_tok_t *first, a2ui_span_t *span_out);

#endif
