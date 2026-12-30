#include "lib/view/a2ui/src/a2ui_priv.h"

typedef struct emit_ctx_t {
    a2ui_view_scratch_t *scratch;
    core_buf_t *out;
} emit_ctx_t;

static const a2ui_view_comp_t *find_comp(const a2ui_view_surface_t *surface, core_str_t comp_id) {
    for (size_t index = 0u; index < surface->comp_count; index++) {
        if (core_str_eq(surface->mem.comps[index].comp_id, comp_id)) {
            return &surface->mem.comps[index];
        }
    }
    return NULL;
}

static bool props_equal(
    const a2ui_view_surface_t *left_surf,
    const a2ui_view_comp_t *left_comp,
    const a2ui_view_surface_t *right_surf,
    const a2ui_view_comp_t *right_comp) {
    if (left_comp->prop_count != right_comp->prop_count) {
        return false;
    }
    for (size_t index = 0u; index < left_comp->prop_count; index++) {
        const a2ui_view_prop_t *left_prop = &left_surf->mem.props[left_comp->prop_start + index];
        const a2ui_view_prop_t *right_prop = &right_surf->mem.props[right_comp->prop_start + index];
        if (!core_str_eq(left_prop->key, right_prop->key) || !core_str_eq(left_prop->json, right_prop->json)) {
            return false;
        }
    }
    return true;
}

static bool comp_changed(
    const a2ui_view_surface_t *prev_surface,
    const a2ui_view_surface_t *next_surface,
    const a2ui_view_comp_t *next_comp) {
    if (prev_surface == NULL) {
        return true;
    }
    const a2ui_view_comp_t *prev_comp = find_comp(prev_surface, next_comp->comp_id);
    if (prev_comp == NULL || !core_str_eq(prev_comp->type, next_comp->type)) {
        return true;
    }
    return !props_equal(prev_surface, prev_comp, next_surface, next_comp);
}

static a2ui_view_rc_t write_one_component(
    const a2ui_view_surface_t *surface,
    const a2ui_view_comp_t *comp,
    a2ui_view_scratch_t *scratch,
    json_writer_t *writer) {
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("id"));
    json_w_string(writer, comp->comp_id);
    json_w_key(writer, core_str_from_cstr("component"));
    json_w_string(writer, comp->type);
    for (size_t index = 0u; index < comp->prop_count; index++) {
        const a2ui_view_prop_t *prop = &surface->mem.props[comp->prop_start + index];
        json_w_key(writer, prop->key);
        a2ui_view_rc_t replay_rc = a2ui_view_replay_json(scratch, writer, prop->json);
        if (replay_rc != A2UI_VIEW_OK) {
            return replay_rc;
        }
    }
    json_w_end_object(writer);
    return json_w_ok(writer) ? A2UI_VIEW_OK : A2UI_VIEW_OVERFLOW;
}

static a2ui_view_rc_t emit_comp_array(
    const a2ui_view_surface_t *prev_surface,
    const a2ui_view_surface_t *next_surface,
    a2ui_view_scratch_t *scratch,
    json_writer_t *writer) {
    size_t changed_count = 0u;
    json_w_begin_array(writer);
    for (size_t index = 0u; index < next_surface->comp_count; index++) {
        const a2ui_view_comp_t *comp = &next_surface->mem.comps[index];
        if (!comp_changed(prev_surface, next_surface, comp)) {
            continue;
        }
        a2ui_view_rc_t comp_rc = write_one_component(next_surface, comp, scratch, writer);
        if (comp_rc != A2UI_VIEW_OK) {
            return comp_rc;
        }
        changed_count++;
    }
    json_w_end_array(writer);
    if (changed_count == 0u) {
        return A2UI_VIEW_OK;
    }
    return json_w_done(writer) ? A2UI_VIEW_OK : A2UI_VIEW_OVERFLOW;
}

static a2ui_view_rc_t emit_components_diff(
    const a2ui_view_surface_t *prev_surface,
    const a2ui_view_surface_t *next_surface,
    emit_ctx_t *ctx) {
    core_buf_t json_buf;
    json_writer_t writer;
    if (!core_buf_init(&json_buf, ctx->scratch->json_room, sizeof ctx->scratch->json_room) ||
        !json_w_init(&writer, &json_buf)) {
        return A2UI_VIEW_BAD_ARG;
    }
    a2ui_view_rc_t arr_rc = emit_comp_array(prev_surface, next_surface, ctx->scratch, &writer);
    if (arr_rc != A2UI_VIEW_OK || core_buf_len(&json_buf) == sizeof "[]" - 1u) {
        return arr_rc;
    }
    a2ui_update_components_t msg = {next_surface->version, next_surface->surface_id, core_buf_str(&json_buf)};
    return a2ui_view_map_wire_rc(a2ui_encode_update_components(ctx->out, &ctx->scratch->wire, &msg));
}

static a2ui_view_rc_t write_one_root_entry(
    const a2ui_view_data_t *entry,
    a2ui_view_scratch_t *scratch,
    json_writer_t *writer) {
    core_str_t seg_key;
    if (!a2ui_view_unescape_segment(entry->path, (char *)scratch->wire.room, sizeof scratch->wire.room, &seg_key)) {
        return A2UI_VIEW_OVERFLOW;
    }
    json_w_key(writer, seg_key);
    return a2ui_view_replay_json(scratch, writer, entry->json);
}

static a2ui_view_rc_t write_root_entries(
    const a2ui_view_surface_t *surface,
    a2ui_view_scratch_t *scratch,
    json_writer_t *writer,
    size_t *out_count) {
    json_w_begin_object(writer);
    for (size_t index = 0u; index < surface->data_count; index++) {
        const a2ui_view_data_t *entry = &surface->mem.data[index];
        if (!a2ui_view_pointer_is_single(entry->path)) {
            continue;
        }
        a2ui_view_rc_t entry_rc = write_one_root_entry(entry, scratch, writer);
        if (entry_rc != A2UI_VIEW_OK) {
            return entry_rc;
        }
        (*out_count)++;
    }
    json_w_end_object(writer);
    return json_w_done(writer) ? A2UI_VIEW_OK : A2UI_VIEW_OVERFLOW;
}

static a2ui_view_rc_t emit_root_data_object(const a2ui_view_surface_t *surface, emit_ctx_t *ctx) {
    core_buf_t json_buf;
    json_writer_t writer;
    size_t root_count = 0u;
    if (!core_buf_init(&json_buf, ctx->scratch->json_room, sizeof ctx->scratch->json_room) ||
        !json_w_init(&writer, &json_buf)) {
        return A2UI_VIEW_BAD_ARG;
    }
    a2ui_view_rc_t obj_rc = write_root_entries(surface, ctx->scratch, &writer, &root_count);
    if (obj_rc != A2UI_VIEW_OK || root_count == 0u) {
        return obj_rc;
    }
    a2ui_update_data_t msg = {surface->version, surface->surface_id, {NULL, 0u}, false, core_buf_str(&json_buf)};
    return a2ui_view_map_wire_rc(a2ui_encode_update_data_model(ctx->out, &ctx->scratch->wire, &msg));
}

static a2ui_view_rc_t send_data_path(
    const a2ui_view_surface_t *surface,
    core_str_t path,
    core_str_t json_val,
    emit_ctx_t *ctx) {
    a2ui_update_data_t msg = {surface->version, surface->surface_id, path, true, json_val};
    return a2ui_view_map_wire_rc(a2ui_encode_update_data_model(ctx->out, &ctx->scratch->wire, &msg));
}

static a2ui_view_rc_t emit_nested_data_full(const a2ui_view_surface_t *surface, emit_ctx_t *ctx) {
    for (size_t index = 0u; index < surface->data_count; index++) {
        const a2ui_view_data_t *entry = &surface->mem.data[index];
        if (a2ui_view_pointer_is_single(entry->path)) {
            continue;
        }
        a2ui_view_rc_t enc_rc = send_data_path(surface, entry->path, entry->json, ctx);
        if (enc_rc != A2UI_VIEW_OK) {
            return enc_rc;
        }
    }
    return A2UI_VIEW_OK;
}

static bool valid_meta(const a2ui_view_surface_t *surface) {
    if (surface == NULL || surface->surface_id.len == 0u || surface->catalog_id.len == 0u) {
        return false;
    }
    return core_str_eq(surface->version, core_str_from_cstr("1.0"));
}

static a2ui_view_rc_t finish_or_truncate(core_buf_t *out, size_t start_len, a2ui_view_rc_t step_rc) {
    if (step_rc != A2UI_VIEW_OK) {
        core_buf_truncate(out, start_len);
    }
    return step_rc;
}

static bool has_removed_component(
    const a2ui_view_surface_t *prev_surface,
    const a2ui_view_surface_t *next_surface) {
    for (size_t index = 0u; index < prev_surface->comp_count; index++) {
        if (find_comp(next_surface, prev_surface->mem.comps[index].comp_id) == NULL) {
            return true;
        }
    }
    return false;
}

static a2ui_view_rc_t emit_data(
    const a2ui_view_surface_t *prev_surface,
    const a2ui_view_surface_t *next_surface,
    emit_ctx_t *ctx) {
    if (prev_surface != NULL) {
        return a2ui_view_emit_data_diff(prev_surface, next_surface, ctx->scratch, ctx->out);
    }
    a2ui_view_rc_t step_rc = emit_root_data_object(next_surface, ctx);
    return step_rc == A2UI_VIEW_OK ? emit_nested_data_full(next_surface, ctx) : step_rc;
}

static a2ui_view_rc_t emit_parts(
    const a2ui_view_surface_t *prev_surface,
    const a2ui_view_surface_t *next_surface,
    emit_ctx_t *ctx) {
    a2ui_view_rc_t step_rc = A2UI_VIEW_OK;
    if (next_surface->data_first) {
        step_rc = emit_data(prev_surface, next_surface, ctx);
    }
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = emit_components_diff(prev_surface, next_surface, ctx);
    }
    if (step_rc == A2UI_VIEW_OK && !next_surface->data_first) {
        step_rc = emit_data(prev_surface, next_surface, ctx);
    }
    return step_rc;
}

static a2ui_view_rc_t emit_full_body(const a2ui_view_surface_t *surface, emit_ctx_t *ctx) {
    a2ui_view_rc_t step_rc = a2ui_view_map_wire_rc(
        a2ui_encode_create_surface(ctx->out, surface->version, surface->surface_id, surface->catalog_id));
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = emit_parts(NULL, surface, ctx);
    }
    return step_rc;
}

a2ui_view_rc_t a2ui_view_emit_full(
    const a2ui_view_surface_t *surface,
    a2ui_view_scratch_t *scratch,
    core_buf_t *out) {
    if (!valid_meta(surface) || scratch == NULL || out == NULL) {
        return A2UI_VIEW_BAD_ARG;
    }
    emit_ctx_t ctx = {scratch, out};
    size_t start_len = core_buf_len(out);
    a2ui_view_rc_t step_rc = emit_full_body(surface, &ctx);
    return finish_or_truncate(out, start_len, step_rc);
}

static a2ui_view_rc_t emit_removal_resend(const a2ui_view_surface_t *next_surface, emit_ctx_t *ctx) {
    a2ui_view_rc_t step_rc = a2ui_view_map_wire_rc(
        a2ui_encode_delete_surface(ctx->out, next_surface->version, next_surface->surface_id));
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = emit_full_body(next_surface, ctx);
    }
    return step_rc;
}

static a2ui_view_rc_t emit_diff_body(
    const a2ui_view_surface_t *prev_surface,
    const a2ui_view_surface_t *next_surface,
    emit_ctx_t *ctx) {
    if (has_removed_component(prev_surface, next_surface)) {
        return emit_removal_resend(next_surface, ctx);
    }
    return emit_parts(prev_surface, next_surface, ctx);
}

a2ui_view_rc_t a2ui_view_emit_diff(
    const a2ui_view_surface_t *prev_surface,
    const a2ui_view_surface_t *next_surface,
    a2ui_view_scratch_t *scratch,
    core_buf_t *out) {
    if (!valid_meta(prev_surface) || !valid_meta(next_surface) || scratch == NULL || out == NULL ||
        !core_str_eq(prev_surface->surface_id, next_surface->surface_id)) {
        return A2UI_VIEW_BAD_ARG;
    }
    emit_ctx_t ctx = {scratch, out};
    size_t start_len = core_buf_len(out);
    return finish_or_truncate(out, start_len, emit_diff_body(prev_surface, next_surface, &ctx));
}
