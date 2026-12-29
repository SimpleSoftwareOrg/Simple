#ifndef LIB_VIEW_A2UI_SRC_A2UI_PRIV_H
#define LIB_VIEW_A2UI_SRC_A2UI_PRIV_H

#include "lib/view/a2ui/a2ui.h"

enum a2ui_view_limit_t {
    A2UI_VIEW_DATA_LIMIT = 4096
};

__attribute__((warn_unused_result)) a2ui_view_rc_t a2ui_view_map_wire_rc(a2ui_out_rc_t wire_rc);
__attribute__((warn_unused_result)) a2ui_view_rc_t a2ui_view_copy_text(a2ui_view_surface_t *surface, core_str_t src, core_str_t *dst);
__attribute__((warn_unused_result)) a2ui_view_rc_t a2ui_view_compact_json(a2ui_view_scratch_t *scratch, core_str_t json_in, core_str_t *json_out);
__attribute__((warn_unused_result)) a2ui_view_rc_t a2ui_view_write_raw_token(json_writer_t *writer, const jpull_tok_t *tok);
__attribute__((warn_unused_result)) a2ui_view_rc_t a2ui_view_replay_json(a2ui_view_scratch_t *scratch, json_writer_t *writer, core_str_t json_in);
__attribute__((warn_unused_result)) a2ui_view_rc_t a2ui_view_encode_str_json(a2ui_view_scratch_t *scratch, core_str_t text, core_str_t *json_out);
__attribute__((warn_unused_result)) a2ui_view_rc_t a2ui_view_encode_children_json(
    a2ui_view_scratch_t *scratch,
    const core_str_t *child_ids,
    size_t child_count,
    core_str_t *json_out);
__attribute__((warn_unused_result)) a2ui_view_rc_t a2ui_view_encode_i64_json(a2ui_view_scratch_t *scratch, int64_t value, core_str_t *json_out);
__attribute__((warn_unused_result)) bool a2ui_view_valid_pointer(core_str_t path);
__attribute__((warn_unused_result)) a2ui_view_rc_t a2ui_view_check_pointer_rules(core_str_t path);
__attribute__((warn_unused_result)) bool a2ui_view_paths_mix_container(core_str_t left_path, core_str_t right_path);
__attribute__((warn_unused_result)) core_str_t a2ui_view_top_key_path(core_str_t path);
__attribute__((warn_unused_result)) bool a2ui_view_pointer_is_single(core_str_t path);
__attribute__((warn_unused_result)) bool a2ui_view_unescape_segment(core_str_t path, char *out_buf, size_t out_cap, core_str_t *out_key);
__attribute__((warn_unused_result)) a2ui_view_rc_t a2ui_view_emit_data_diff(
    const a2ui_view_surface_t *prev_surface,
    const a2ui_view_surface_t *next_surface,
    a2ui_view_scratch_t *scratch,
    core_buf_t *out);

#endif
