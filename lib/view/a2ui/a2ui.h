#ifndef LIB_VIEW_A2UI_A2UI_H
#define LIB_VIEW_A2UI_A2UI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/fmt/jpull/jpull.h"
#include "lib/fmt/jw/jw.h"

enum {
    A2UI_VIEW_MAX_DEPTH = A2UI_MAX_DEPTH
};

typedef enum a2ui_view_rc_t {
    A2UI_VIEW_OK = 0,
    A2UI_VIEW_BAD_ARG,
    A2UI_VIEW_CAP_COMPONENTS,
    A2UI_VIEW_CAP_PROPS,
    A2UI_VIEW_CAP_DATA,
    A2UI_VIEW_CAP_TEXT,
    A2UI_VIEW_DUP_ID,
    A2UI_VIEW_DUP_PROP,
    A2UI_VIEW_DUP_PATH,
    A2UI_VIEW_BAD_JSON,
    A2UI_VIEW_BAD_UTF8,
    A2UI_VIEW_DEPTH,
    A2UI_VIEW_OVERFLOW,
    A2UI_VIEW_BAD_PATH,
    A2UI_VIEW_MIXED_CONTAINER,
    A2UI_VIEW_SECRET_FIELD
} a2ui_view_rc_t;

typedef struct a2ui_view_prop_t {
    core_str_t key;
    core_str_t json;
} a2ui_view_prop_t;

typedef struct a2ui_view_comp_t {
    core_str_t comp_id;
    core_str_t type;
    size_t prop_start;
    size_t prop_count;
} a2ui_view_comp_t;

typedef struct a2ui_view_data_t {
    core_str_t path;
    core_str_t json;
} a2ui_view_data_t;

typedef struct a2ui_view_caps_t {
    size_t component_cap;
    size_t prop_cap;
    size_t data_cap;
    size_t text_cap;
} a2ui_view_caps_t;

typedef struct a2ui_view_mem_t {
    a2ui_view_comp_t *comps;
    a2ui_view_prop_t *props;
    a2ui_view_data_t *data;
    char *text;
} a2ui_view_mem_t;

typedef struct a2ui_view_surface_t {
    core_str_t version;
    core_str_t surface_id;
    core_str_t catalog_id;
    a2ui_view_caps_t caps;
    a2ui_view_mem_t mem;
    size_t comp_count;
    size_t prop_count;
    size_t data_count;
    size_t text_used;
    size_t active_comp;
    bool has_active_comp;
    bool data_first;
} a2ui_view_surface_t;

typedef struct a2ui_view_scratch_t {
    a2ui_out_scratch_t wire;
    jpull_t pull;
    char json_room[A2UI_MAX_OUTBOUND_LINE];
} a2ui_view_scratch_t;

__attribute__((warn_unused_result)) a2ui_view_rc_t a2ui_view_init(
    a2ui_view_surface_t *surface,
    const a2ui_view_caps_t *caps,
    const a2ui_view_mem_t *mem);

void a2ui_view_reset(a2ui_view_surface_t *surface);

__attribute__((warn_unused_result)) a2ui_view_rc_t a2ui_view_set_meta(
    a2ui_view_surface_t *surface,
    core_str_t version,
    core_str_t surface_id,
    core_str_t catalog_id);

void a2ui_view_send_data_first(a2ui_view_surface_t *surface);

__attribute__((warn_unused_result)) a2ui_view_rc_t a2ui_view_begin_component(
    a2ui_view_surface_t *surface,
    core_str_t comp_id,
    core_str_t comp_type);

__attribute__((warn_unused_result)) a2ui_view_rc_t a2ui_view_prop_json(
    a2ui_view_surface_t *surface,
    a2ui_view_scratch_t *scratch,
    core_str_t key,
    core_str_t json_value);

__attribute__((warn_unused_result)) a2ui_view_rc_t a2ui_view_prop_str(
    a2ui_view_surface_t *surface,
    a2ui_view_scratch_t *scratch,
    core_str_t key,
    core_str_t text);

__attribute__((warn_unused_result)) a2ui_view_rc_t a2ui_view_prop_children(
    a2ui_view_surface_t *surface,
    a2ui_view_scratch_t *scratch,
    const core_str_t *child_ids,
    size_t child_count);

__attribute__((warn_unused_result)) a2ui_view_rc_t a2ui_view_set_data_json(
    a2ui_view_surface_t *surface,
    a2ui_view_scratch_t *scratch,
    core_str_t path,
    core_str_t json_value);

__attribute__((warn_unused_result)) a2ui_view_rc_t a2ui_view_set_data_i64(
    a2ui_view_surface_t *surface,
    a2ui_view_scratch_t *scratch,
    core_str_t path,
    int64_t value);

__attribute__((warn_unused_result)) a2ui_view_rc_t a2ui_view_emit_full(
    const a2ui_view_surface_t *surface,
    a2ui_view_scratch_t *scratch,
    core_buf_t *out);

__attribute__((warn_unused_result)) a2ui_view_rc_t a2ui_view_emit_diff(
    const a2ui_view_surface_t *prev_surface,
    const a2ui_view_surface_t *next_surface,
    a2ui_view_scratch_t *scratch,
    core_buf_t *out);

#endif
