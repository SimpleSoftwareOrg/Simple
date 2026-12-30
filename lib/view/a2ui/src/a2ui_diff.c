#include <string.h>

#include "lib/view/a2ui/src/a2ui_priv.h"

enum {
    DIFF_RESET_CAP = 4096u,
    DIFF_HASH_SLOTS = 8192u,
    DIFF_HASH_MASK = DIFF_HASH_SLOTS - 1u,
    DIFF_HASH_OFFSET = DIFF_RESET_CAP * sizeof(uint32_t)
};

enum { DIFF_JSON_PLAIN = 0, DIFF_JSON_OBJECT = 1, DIFF_JSON_ARRAY = 2 };

static const uint32_t diff_fnv_offset_basis = 2166136261u;
static const uint32_t diff_fnv_prime = 16777619u;

static const uint32_t diff_empty_slot = 0xFFFFFFFFu;

typedef struct diff_out_t {
    const a2ui_view_surface_t *surface;
    a2ui_view_scratch_t *scratch;
    core_buf_t *out;
} diff_out_t;

static uint32_t load_u32(const char *room, size_t slot) {
    uint32_t value = 0u;
    memcpy(&value, room + slot * sizeof value, sizeof value);
    return value;
}

static void store_u32(char *room, size_t slot, uint32_t value) {
    memcpy(room + slot * sizeof value, &value, sizeof value);
}

static uint32_t hash_str(core_str_t text) {
    uint32_t hash = diff_fnv_offset_basis;
    for (size_t index = 0u; index < text.len; index++) {
        hash ^= (uint8_t)text.ptr[index];
        hash *= diff_fnv_prime;
    }
    return hash;
}

static void build_path_hash(char *room, const a2ui_view_surface_t *surface) {
    char *table = room + DIFF_HASH_OFFSET;
    for (size_t slot = 0u; slot < DIFF_HASH_SLOTS; slot++) {
        store_u32(table, slot, diff_empty_slot);
    }
    uint32_t entry_num = 0u;
    for (size_t index = 0u; index < surface->data_count; index++) {
        size_t slot = (size_t)(hash_str(surface->mem.data[index].path) & DIFF_HASH_MASK);
        while (load_u32(table, slot) != diff_empty_slot) {
            slot = (slot + 1u) & DIFF_HASH_MASK;
        }
        store_u32(table, slot, entry_num);
        entry_num++;
    }
}

static const a2ui_view_data_t *lookup_data(
    const char *room,
    const a2ui_view_surface_t *surface,
    core_str_t path) {
    const char *table = room + DIFF_HASH_OFFSET;
    size_t slot = (size_t)(hash_str(path) & DIFF_HASH_MASK);
    for (;;) {
        uint32_t entry_idx = load_u32(table, slot);
        if (entry_idx == diff_empty_slot) {
            return NULL;
        }
        if (core_str_eq(surface->mem.data[entry_idx].path, path)) {
            return &surface->mem.data[entry_idx];
        }
        slot = (slot + 1u) & DIFF_HASH_MASK;
    }
}

static int json_value_kind(core_str_t json) {
    if (json.len == 0u) {
        return DIFF_JSON_PLAIN;
    }
    if (json.ptr[0] == '{') {
        return DIFF_JSON_OBJECT;
    }
    return (json.ptr[0] == '[') ? DIFF_JSON_ARRAY : DIFF_JSON_PLAIN;
}

static bool key_in_reset_list(
    const char *room,
    size_t reset_count,
    const a2ui_view_surface_t *prev_surface,
    core_str_t top_key) {
    for (size_t index = 0u; index < reset_count; index++) {
        uint32_t prev_idx = load_u32(room, index);
        if (core_str_eq(a2ui_view_top_key_path(prev_surface->mem.data[prev_idx].path), top_key)) {
            return true;
        }
    }
    return false;
}

static size_t collect_reset_keys(
    char *room,
    const a2ui_view_surface_t *prev_surface,
    const a2ui_view_surface_t *next_surface) {
    build_path_hash(room, next_surface);
    size_t reset_count = 0u;
    uint32_t entry_num = 0u;
    for (size_t index = 0u; index < prev_surface->data_count; index++) {
        const a2ui_view_data_t *prev_entry = &prev_surface->mem.data[index];
        core_str_t top_key = a2ui_view_top_key_path(prev_entry->path);
        if (!key_in_reset_list(room, reset_count, prev_surface, top_key)) {
            const a2ui_view_data_t *next_entry = lookup_data(room, next_surface, prev_entry->path);
            if (next_entry == NULL || json_value_kind(prev_entry->json) != json_value_kind(next_entry->json)) {
                store_u32(room, reset_count, entry_num);
                reset_count++;
            }
        }
        entry_num++;
    }
    return reset_count;
}

static a2ui_view_rc_t send_data_path(const diff_out_t *dest, core_str_t path, core_str_t json_val) {
    a2ui_update_data_t msg = {dest->surface->version, dest->surface->surface_id, path, true, json_val};
    return a2ui_view_map_wire_rc(a2ui_encode_update_data_model(dest->out, &dest->scratch->wire, &msg));
}

static a2ui_view_rc_t emit_one_top_key_reset(const diff_out_t *dest, core_str_t top_key) {
    a2ui_view_rc_t enc_rc = send_data_path(dest, top_key, core_str_from_cstr("null"));
    if (enc_rc != A2UI_VIEW_OK) {
        return enc_rc;
    }
    for (size_t index = 0u; index < dest->surface->data_count; index++) {
        const a2ui_view_data_t *next_entry = &dest->surface->mem.data[index];
        if (!core_str_eq(a2ui_view_top_key_path(next_entry->path), top_key)) {
            continue;
        }
        enc_rc = send_data_path(dest, next_entry->path, next_entry->json);
        if (enc_rc != A2UI_VIEW_OK) {
            return enc_rc;
        }
    }
    return A2UI_VIEW_OK;
}

static a2ui_view_rc_t emit_resets(
    const a2ui_view_surface_t *prev_surface,
    const diff_out_t *dest,
    size_t reset_count) {
    char *room = dest->scratch->json_room;
    for (size_t index = 0u; index < reset_count; index++) {
        uint32_t prev_idx = load_u32(room, index);
        core_str_t top_key = a2ui_view_top_key_path(prev_surface->mem.data[prev_idx].path);
        a2ui_view_rc_t enc_rc = emit_one_top_key_reset(dest, top_key);
        if (enc_rc != A2UI_VIEW_OK) {
            return enc_rc;
        }
    }
    return A2UI_VIEW_OK;
}

static a2ui_view_rc_t emit_non_reset_updates(
    const a2ui_view_surface_t *prev_surface,
    const diff_out_t *dest,
    size_t reset_count) {
    char *room = dest->scratch->json_room;
    build_path_hash(room, prev_surface);
    for (size_t index = 0u; index < dest->surface->data_count; index++) {
        const a2ui_view_data_t *next_entry = &dest->surface->mem.data[index];
        if (key_in_reset_list(room, reset_count, prev_surface, a2ui_view_top_key_path(next_entry->path))) {
            continue;
        }
        const a2ui_view_data_t *prev_entry = lookup_data(room, prev_surface, next_entry->path);
        if (prev_entry != NULL && core_str_eq(prev_entry->json, next_entry->json)) {
            continue;
        }
        a2ui_view_rc_t step_rc = send_data_path(dest, next_entry->path, next_entry->json);
        if (step_rc != A2UI_VIEW_OK) {
            return step_rc;
        }
    }
    return A2UI_VIEW_OK;
}

a2ui_view_rc_t a2ui_view_emit_data_diff(
    const a2ui_view_surface_t *prev_surface,
    const a2ui_view_surface_t *next_surface,
    a2ui_view_scratch_t *scratch,
    core_buf_t *out) {
    diff_out_t dest = {next_surface, scratch, out};
    size_t reset_count = collect_reset_keys(scratch->json_room, prev_surface, next_surface);
    a2ui_view_rc_t step_rc = emit_resets(prev_surface, &dest, reset_count);
    if (step_rc != A2UI_VIEW_OK) {
        return step_rc;
    }
    return emit_non_reset_updates(prev_surface, &dest, reset_count);
}
