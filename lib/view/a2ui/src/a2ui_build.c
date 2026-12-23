#include <string.h>

#include "lib/view/a2ui/src/a2ui_priv.h"

static bool has_comp_id(const a2ui_view_surface_t *surface, core_str_t comp_id) {
    for (size_t index = 0u; index < surface->comp_count; index++) {
        if (core_str_eq(surface->mem.comps[index].comp_id, comp_id)) {
            return true;
        }
    }
    return false;
}

static bool has_prop_key(const a2ui_view_surface_t *surface, const a2ui_view_comp_t *comp, core_str_t key) {
    for (size_t index = 0u; index < comp->prop_count; index++) {
        if (core_str_eq(surface->mem.props[comp->prop_start + index].key, key)) {
            return true;
        }
    }
    return false;
}

static bool is_reserved_prop_key(core_str_t key) {
    return core_str_eq(key, core_str_from_cstr("id")) || core_str_eq(key, core_str_from_cstr("component"));
}

static bool is_secret_field(core_str_t key, core_str_t compact_json) {
    if (!core_str_eq(key, core_str_from_cstr("variant"))) {
        return false;
    }
    bool is_bound_later = compact_json.len > 0u && compact_json.ptr[0] == '{';
    return is_bound_later || core_str_eq(compact_json, core_str_from_cstr("\"obscured\""));
}

static bool paths_overlap(core_str_t left_path, core_str_t right_path) {
    if (core_str_eq(left_path, right_path)) {
        return true;
    }
    if (left_path.len < right_path.len &&
        memcmp(left_path.ptr, right_path.ptr, left_path.len) == 0 &&
        right_path.ptr[left_path.len] == '/') {
        return true;
    }
    if (right_path.len < left_path.len &&
        memcmp(left_path.ptr, right_path.ptr, right_path.len) == 0 &&
        left_path.ptr[right_path.len] == '/') {
        return true;
    }
    return false;
}

static bool has_data_path(const a2ui_view_surface_t *surface, core_str_t path) {
    for (size_t index = 0u; index < surface->data_count; index++) {
        if (paths_overlap(surface->mem.data[index].path, path)) {
            return true;
        }
    }
    return false;
}

static bool valid_mem(const a2ui_view_caps_t *caps, const a2ui_view_mem_t *mem) {
    if (caps->component_cap > 0u && mem->comps == NULL) {
        return false;
    }
    if (caps->prop_cap > 0u && mem->props == NULL) {
        return false;
    }
    if (caps->data_cap > 0u && mem->data == NULL) {
        return false;
    }
    if (caps->text_cap > 0u && mem->text == NULL) {
        return false;
    }
    return true;
}

a2ui_view_rc_t a2ui_view_copy_text(a2ui_view_surface_t *surface, core_str_t src, core_str_t *dst) {
    if (src.len > surface->caps.text_cap - surface->text_used) {
        return A2UI_VIEW_CAP_TEXT;
    }
    char *target = surface->mem.text + surface->text_used;
    if (src.len > 0u) {
        memcpy(target, src.ptr, src.len);
    }
    surface->text_used += src.len;
    dst->ptr = target;
    dst->len = src.len;
    return A2UI_VIEW_OK;
}

static a2ui_view_rc_t copy_pair(
    a2ui_view_surface_t *surface,
    core_str_t first_src,
    core_str_t second_src,
    core_str_t *stored_pair) {
    size_t saved_used = surface->text_used;
    a2ui_view_rc_t step_rc = a2ui_view_copy_text(surface, first_src, &stored_pair[0]);
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_copy_text(surface, second_src, &stored_pair[1]);
    }
    if (step_rc != A2UI_VIEW_OK) {
        surface->text_used = saved_used;
    }
    return step_rc;
}

a2ui_view_rc_t a2ui_view_init(
    a2ui_view_surface_t *surface,
    const a2ui_view_caps_t *caps,
    const a2ui_view_mem_t *mem) {
    if (surface == NULL || caps == NULL || mem == NULL || !valid_mem(caps, mem)) {
        return A2UI_VIEW_BAD_ARG;
    }
    if (caps->data_cap > (size_t)A2UI_VIEW_DATA_LIMIT) {
        return A2UI_VIEW_CAP_DATA;
    }
    memset(surface, 0, sizeof *surface);
    surface->caps = *caps;
    surface->mem = *mem;
    return A2UI_VIEW_OK;
}

void a2ui_view_reset(a2ui_view_surface_t *surface) {
    if (surface == NULL) {
        return;
    }
    surface->version = (core_str_t){NULL, 0u};
    surface->surface_id = (core_str_t){NULL, 0u};
    surface->catalog_id = (core_str_t){NULL, 0u};
    surface->comp_count = 0u;
    surface->prop_count = 0u;
    surface->data_count = 0u;
    surface->text_used = 0u;
    surface->active_comp = 0u;
    surface->has_active_comp = false;
    surface->data_first = false;
}

void a2ui_view_send_data_first(a2ui_view_surface_t *surface) {
    if (surface != NULL) {
        surface->data_first = true;
    }
}

a2ui_view_rc_t a2ui_view_set_meta(
    a2ui_view_surface_t *surface,
    core_str_t version,
    core_str_t surface_id,
    core_str_t catalog_id) {
    if (surface == NULL || surface_id.ptr == NULL || surface_id.len == 0u || catalog_id.ptr == NULL ||
        catalog_id.len == 0u || !core_str_eq(version, core_str_from_cstr("1.0"))) {
        return A2UI_VIEW_BAD_ARG;
    }
    size_t saved_used = surface->text_used;
    core_str_t stored_ver;
    core_str_t stored_pair[2];
    a2ui_view_rc_t step_rc = a2ui_view_copy_text(surface, version, &stored_ver);
    step_rc = (step_rc == A2UI_VIEW_OK) ? copy_pair(surface, surface_id, catalog_id, stored_pair) : step_rc;
    if (step_rc != A2UI_VIEW_OK) {
        surface->text_used = saved_used;
        return step_rc;
    }
    surface->version = stored_ver;
    surface->surface_id = stored_pair[0];
    surface->catalog_id = stored_pair[1];
    return A2UI_VIEW_OK;
}

a2ui_view_rc_t a2ui_view_begin_component(
    a2ui_view_surface_t *surface,
    core_str_t comp_id,
    core_str_t comp_type) {
    if (surface == NULL || comp_id.ptr == NULL || comp_id.len == 0u || comp_type.ptr == NULL || comp_type.len == 0u) {
        return A2UI_VIEW_BAD_ARG;
    }
    if (surface->comp_count >= surface->caps.component_cap || has_comp_id(surface, comp_id)) {
        return (surface->comp_count >= surface->caps.component_cap) ? A2UI_VIEW_CAP_COMPONENTS : A2UI_VIEW_DUP_ID;
    }
    core_str_t stored_pair[2];
    a2ui_view_rc_t step_rc = copy_pair(surface, comp_id, comp_type, stored_pair);
    if (step_rc != A2UI_VIEW_OK) {
        return step_rc;
    }
    surface->mem.comps[surface->comp_count] = (a2ui_view_comp_t){stored_pair[0], stored_pair[1], surface->prop_count, 0u};
    surface->active_comp = surface->comp_count;
    surface->comp_count++;
    surface->has_active_comp = true;
    return A2UI_VIEW_OK;
}

static a2ui_view_rc_t store_prop(a2ui_view_surface_t *surface, a2ui_view_comp_t *comp, core_str_t key, core_str_t json) {
    core_str_t stored_pair[2];
    a2ui_view_rc_t step_rc = copy_pair(surface, key, json, stored_pair);
    if (step_rc != A2UI_VIEW_OK) {
        return step_rc;
    }
    surface->mem.props[surface->prop_count] = (a2ui_view_prop_t){stored_pair[0], stored_pair[1]};
    surface->prop_count++;
    comp->prop_count++;
    return A2UI_VIEW_OK;
}

static a2ui_view_rc_t append_prop_compact(a2ui_view_surface_t *surface, core_str_t key, core_str_t compact_json) {
    if (!surface->has_active_comp || key.ptr == NULL || key.len == 0u) {
        return A2UI_VIEW_BAD_ARG;
    }
    a2ui_view_comp_t *comp = &surface->mem.comps[surface->active_comp];
    if (is_reserved_prop_key(key) || has_prop_key(surface, comp, key)) {
        return A2UI_VIEW_DUP_PROP;
    }
    if (is_secret_field(key, compact_json)) {
        return A2UI_VIEW_SECRET_FIELD;
    }
    if (surface->prop_count >= surface->caps.prop_cap) {
        return A2UI_VIEW_CAP_PROPS;
    }
    return store_prop(surface, comp, key, compact_json);
}

a2ui_view_rc_t a2ui_view_prop_json(
    a2ui_view_surface_t *surface,
    a2ui_view_scratch_t *scratch,
    core_str_t key,
    core_str_t json_value) {
    core_str_t compact;
    if (surface == NULL || scratch == NULL || key.ptr == NULL || key.len == 0u) {
        return A2UI_VIEW_BAD_ARG;
    }
    a2ui_view_rc_t compact_rc = a2ui_view_compact_json(scratch, json_value, &compact);
    if (compact_rc != A2UI_VIEW_OK) {
        return compact_rc;
    }
    return append_prop_compact(surface, key, compact);
}

a2ui_view_rc_t a2ui_view_prop_str(
    a2ui_view_surface_t *surface,
    a2ui_view_scratch_t *scratch,
    core_str_t key,
    core_str_t text) {
    core_str_t compact;
    if (surface == NULL || scratch == NULL || key.ptr == NULL || key.len == 0u) {
        return A2UI_VIEW_BAD_ARG;
    }
    a2ui_view_rc_t enc_rc = a2ui_view_encode_str_json(scratch, text, &compact);
    if (enc_rc != A2UI_VIEW_OK) {
        return enc_rc;
    }
    return append_prop_compact(surface, key, compact);
}

a2ui_view_rc_t a2ui_view_prop_children(
    a2ui_view_surface_t *surface,
    a2ui_view_scratch_t *scratch,
    const core_str_t *child_ids,
    size_t child_count) {
    core_str_t compact;
    if (surface == NULL || scratch == NULL) {
        return A2UI_VIEW_BAD_ARG;
    }
    a2ui_view_rc_t enc_rc = a2ui_view_encode_children_json(scratch, child_ids, child_count, &compact);
    if (enc_rc != A2UI_VIEW_OK) {
        return enc_rc;
    }
    return append_prop_compact(surface, core_str_from_cstr("children"), compact);
}

static bool has_mixed_container(const a2ui_view_surface_t *surface, core_str_t path) {
    for (size_t index = 0u; index < surface->data_count; index++) {
        if (a2ui_view_paths_mix_container(surface->mem.data[index].path, path)) {
            return true;
        }
    }
    return false;
}

static a2ui_view_rc_t check_data_insert(const a2ui_view_surface_t *surface, core_str_t path) {
    a2ui_view_rc_t path_rc = a2ui_view_check_pointer_rules(path);
    if (path_rc != A2UI_VIEW_OK) {
        return path_rc;
    }
    if (surface->data_count >= surface->caps.data_cap) {
        return A2UI_VIEW_CAP_DATA;
    }
    if (has_data_path(surface, path)) {
        return A2UI_VIEW_DUP_PATH;
    }
    return has_mixed_container(surface, path) ? A2UI_VIEW_MIXED_CONTAINER : A2UI_VIEW_OK;
}

static a2ui_view_rc_t append_data_compact(a2ui_view_surface_t *surface, core_str_t path, core_str_t compact_json) {
    if (core_str_eq(compact_json, core_str_from_cstr("null"))) {
        return A2UI_VIEW_BAD_JSON;
    }
    a2ui_view_rc_t check_rc = check_data_insert(surface, path);
    if (check_rc != A2UI_VIEW_OK) {
        return check_rc;
    }
    core_str_t stored_pair[2];
    a2ui_view_rc_t step_rc = copy_pair(surface, path, compact_json, stored_pair);
    if (step_rc != A2UI_VIEW_OK) {
        return step_rc;
    }
    surface->mem.data[surface->data_count] = (a2ui_view_data_t){stored_pair[0], stored_pair[1]};
    surface->data_count++;
    return A2UI_VIEW_OK;
}

a2ui_view_rc_t a2ui_view_set_data_json(
    a2ui_view_surface_t *surface,
    a2ui_view_scratch_t *scratch,
    core_str_t path,
    core_str_t json_value) {
    core_str_t compact;
    if (surface == NULL || scratch == NULL) {
        return A2UI_VIEW_BAD_ARG;
    }
    a2ui_view_rc_t compact_rc = a2ui_view_compact_json(scratch, json_value, &compact);
    if (compact_rc != A2UI_VIEW_OK) {
        return compact_rc;
    }
    return append_data_compact(surface, path, compact);
}

a2ui_view_rc_t a2ui_view_set_data_i64(
    a2ui_view_surface_t *surface,
    a2ui_view_scratch_t *scratch,
    core_str_t path,
    int64_t value) {
    core_str_t compact;
    if (surface == NULL || scratch == NULL) {
        return A2UI_VIEW_BAD_ARG;
    }
    a2ui_view_rc_t enc_rc = a2ui_view_encode_i64_json(scratch, value, &compact);
    if (enc_rc != A2UI_VIEW_OK) {
        return enc_rc;
    }
    return append_data_compact(surface, path, compact);
}
