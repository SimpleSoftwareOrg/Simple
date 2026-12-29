#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/a2ui/a2ui.h"
#include "lib/view/a2ui/tests/a2ui_peer.h"

enum {
    FUZZ_MAX_COMPS = 4,
    FUZZ_MAX_PROPS = 8,
    FUZZ_MAX_DATA = 10,
    FUZZ_TEXT_CAP = 1024,
    FUZZ_SMALL_CAP = 1040
};

typedef struct fuzz_arena_t {
    a2ui_view_comp_t comps[FUZZ_MAX_COMPS];
    a2ui_view_prop_t props[FUZZ_MAX_PROPS];
    a2ui_view_data_t data[FUZZ_MAX_DATA];
    char text[FUZZ_TEXT_CAP];
} fuzz_arena_t;

static a2ui_view_scratch_t scratch;
static fuzz_arena_t arena_prev;
static fuzz_arena_t arena_prev_snap;
static fuzz_arena_t arena_next;
static peer_state_t peer_actual;
static peer_state_t peer_before;
static peer_state_t peer_expected;
static a2ui_view_surface_t prev_surface;
static a2ui_view_surface_t prev_surface_snap;
static a2ui_view_surface_t next_surface;
static char out_storage[A2UI_MAX_OUTBOUND_LINE];
static char small_storage[FUZZ_SMALL_CAP];

static const char *comp_names[3] = {"c0", "c1", "c2"};
static const char *data_paths[FUZZ_MAX_DATA] = {
    "/d0", "/grp", "/grp/a", "/grp/b", "/lst/0", "/lst/1", "/lst/2", "/lst/5", "/0", "/1"};

static uint8_t byte_at(const uint8_t *bytes, size_t len, size_t index) {
    return (index < len) ? bytes[index] : 0u;
}

static void add_children_list(a2ui_view_surface_t *surface, const core_str_t *children, size_t child_count) {
    if (a2ui_view_prop_children(surface, &scratch, children, child_count) != A2UI_VIEW_OK) {
        abort();
    }
}

typedef struct fuzz_slice_t {
    const uint8_t *bytes;
    size_t len;
} fuzz_slice_t;

static void add_child_comp(a2ui_view_surface_t *surface, size_t comp_idx, fuzz_slice_t slice, bool nest_next) {
    uint8_t type_bits = byte_at(slice.bytes, slice.len, 1u);
    bool is_alt = ((type_bits >> comp_idx) & 1u) != 0u;
    core_str_t type_name = core_str_from_cstr(nest_next ? "Column" : (is_alt ? "Label" : "Text"));
    char num_buf[32];
    core_buf_t num_out;
    (void)core_buf_init(&num_out, num_buf, sizeof num_buf);
    core_buf_put_u64(&num_out, (uint64_t)byte_at(slice.bytes, slice.len, 3u + comp_idx));
    if (a2ui_view_begin_component(surface, core_str_from_cstr(comp_names[comp_idx]), type_name) != A2UI_VIEW_OK) {
        abort();
    }
    if (nest_next) {
        core_str_t next_child[1] = {core_str_from_cstr(comp_names[comp_idx + 1u])};
        add_children_list(surface, next_child, 1u);
        return;
    }
    if (a2ui_view_prop_str(surface, &scratch, core_str_from_cstr("text"), core_buf_str(&num_out)) != A2UI_VIEW_OK) {
        abort();
    }
}

static void set_typed_data(a2ui_view_surface_t *surface, core_str_t path, uint8_t kind_byte, uint8_t val_byte) {
    a2ui_view_rc_t step_rc = A2UI_VIEW_OK;
    switch (kind_byte % 6u) {
    case 0u:
        step_rc = a2ui_view_set_data_i64(surface, &scratch, path, (int64_t)val_byte - 128);
        break;
    case 1u:
        step_rc = a2ui_view_set_data_json(
            surface, &scratch, path, core_str_from_cstr((val_byte & 1u) ? "\"alt\"" : "\"hi\""));
        break;
    case 2u:
        step_rc = a2ui_view_set_data_json(
            surface, &scratch, path, core_str_from_cstr((val_byte & 1u) ? "true" : "false"));
        break;
    case 3u:
        step_rc = a2ui_view_set_data_json(
            surface, &scratch, path, core_str_from_cstr((val_byte & 1u) ? "{\"a\":5}" : "{\"k\":\"v\"}"));
        break;
    case 4u:
        step_rc = a2ui_view_set_data_json(surface, &scratch, path, core_str_from_cstr("[1,2]"));
        break;
    default:
        step_rc = a2ui_view_set_data_json(surface, &scratch, path, core_str_from_cstr("{}"));
        break;
    }
    if (step_rc != A2UI_VIEW_OK) {
        abort();
    }
}

static void add_fuzz_data(a2ui_view_surface_t *surface, const uint8_t *bytes, size_t len) {
    uint16_t data_mask = (uint16_t)(byte_at(bytes, len, 2u) | ((uint16_t)(byte_at(bytes, len, 13u) & 0x03u) << 8u));
    uint8_t kind_seed = byte_at(bytes, len, 12u);
    bool has_grp = (data_mask & 0x02u) != 0u;
    size_t before_count = surface->data_count;
    if ((kind_seed & 0x80u) != 0u) {
        if (a2ui_view_set_data_json(
                surface, &scratch, core_str_from_cstr("/null_check"), core_str_from_cstr("null")) !=
                A2UI_VIEW_BAD_JSON ||
            surface->data_count != before_count) {
            abort();
        }
    }
    for (size_t index = 0u; index < FUZZ_MAX_DATA; index++) {
        if (((data_mask >> index) & 1u) == 0u) {
            continue;
        }
        if (has_grp && (index == 2u || index == 3u)) {
            continue;
        }
        set_typed_data(
            surface,
            core_str_from_cstr(data_paths[index]),
            (uint8_t)(kind_seed + index),
            byte_at(bytes, len, 6u + index));
    }
}

static size_t collect_root_children(uint8_t flags, uint8_t nest_bits, core_str_t *root_children) {
    size_t root_count = 0u;
    bool has_c0 = (flags & 0x01u) != 0u;
    bool has_c1 = (flags & 0x02u) != 0u;
    bool has_c2 = (flags & 0x04u) != 0u;
    bool nest_c0 = has_c0 && has_c1 && ((nest_bits & 0x01u) != 0u);
    bool nest_c1 = has_c1 && has_c2 && ((nest_bits & 0x02u) != 0u);
    if (has_c0) {
        root_children[root_count++] = core_str_from_cstr(comp_names[0]);
    }
    if (has_c1 && !nest_c0) {
        root_children[root_count++] = core_str_from_cstr(comp_names[1]);
    }
    if (has_c2 && !nest_c1) {
        root_children[root_count++] = core_str_from_cstr(comp_names[2]);
    }
    return root_count;
}

static void build_connected_comps(a2ui_view_surface_t *surface, fuzz_slice_t slice) {
    uint8_t flags = byte_at(slice.bytes, slice.len, 0u);
    uint8_t nest_bits = byte_at(slice.bytes, slice.len, 11u);
    core_str_t root_children[3];
    size_t root_count = collect_root_children(flags, nest_bits, root_children);
    if (a2ui_view_begin_component(surface, core_str_from_cstr("root"), core_str_from_cstr("Column")) != A2UI_VIEW_OK) {
        abort();
    }
    add_children_list(surface, root_children, root_count);
    for (size_t index = 0u; index < 3u; index++) {
        if (((flags >> index) & 1u) == 0u) {
            continue;
        }
        bool has_next = (index < 2u) && (((flags >> (index + 1u)) & 1u) != 0u);
        bool nest_next = has_next && (((nest_bits >> index) & 1u) != 0u);
        add_child_comp(surface, index, slice, nest_next);
    }
}

static void build_surface_from_bytes(
    a2ui_view_surface_t *surface,
    fuzz_arena_t *arena,
    const uint8_t *bytes,
    size_t len) {
    a2ui_view_caps_t caps = {FUZZ_MAX_COMPS, FUZZ_MAX_PROPS, FUZZ_MAX_DATA, FUZZ_TEXT_CAP};
    a2ui_view_mem_t mem = {arena->comps, arena->props, arena->data, arena->text};
    if (a2ui_view_init(surface, &caps, &mem) != A2UI_VIEW_OK ||
        a2ui_view_set_meta(
            surface, core_str_from_cstr("1.0"), core_str_from_cstr("fuzz"), core_str_from_cstr("cat")) != A2UI_VIEW_OK) {
        abort();
    }
    build_connected_comps(surface, (fuzz_slice_t){bytes, len});
    add_fuzz_data(surface, bytes, len);
}

static void check_refused_unchanged(const core_buf_t *small_out) {
    if (core_buf_len(small_out) != 0u || !peer_equals(&peer_actual, &peer_before) ||
        memcmp(&prev_surface, &prev_surface_snap, sizeof prev_surface) != 0 ||
        memcmp(&arena_prev, &arena_prev_snap, sizeof arena_prev) != 0) {
        abort();
    }
}

static void run_refuse_and_retry(size_t small_cap) {
    core_buf_t small_out;
    core_buf_t full_out;
    peer_before = peer_actual;
    prev_surface_snap = prev_surface;
    arena_prev_snap = arena_prev;
    if (!core_buf_init(&small_out, small_storage, small_cap)) {
        abort();
    }
    a2ui_view_rc_t small_rc = a2ui_view_emit_diff(&prev_surface, &next_surface, &scratch, &small_out);
    if (small_rc == A2UI_VIEW_OVERFLOW) {
        check_refused_unchanged(&small_out);
    } else if (small_rc != A2UI_VIEW_OK) {
        abort();
    }
    if (!core_buf_init(&full_out, out_storage, sizeof out_storage) ||
        a2ui_view_emit_diff(&prev_surface, &next_surface, &scratch, &full_out) != A2UI_VIEW_OK) {
        abort();
    }
    if (!peer_apply_all(&peer_actual, core_buf_str(&full_out))) {
        abort();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_buf_t init_out;
    size_t half = size / 2u;
    size_t small_cap = 16u + (size_t)byte_at(data, size, (size > 0u) ? size - 1u : 0u) * 4u;
    build_surface_from_bytes(&prev_surface, &arena_prev, data, half);
    build_surface_from_bytes(&next_surface, &arena_next, data + half, size - half);
    memset(&peer_actual, 0, sizeof peer_actual);
    if (!core_buf_init(&init_out, out_storage, sizeof out_storage) ||
        a2ui_view_emit_full(&prev_surface, &scratch, &init_out) != A2UI_VIEW_OK ||
        !peer_apply_all(&peer_actual, core_buf_str(&init_out))) {
        abort();
    }
    if (!peer_from_surface(&peer_expected, &next_surface)) {
        abort();
    }
    run_refuse_and_retry(small_cap);
    if (!peer_equals(&peer_actual, &peer_expected) || !peer_all_reachable_from_root(&peer_actual)) {
        abort();
    }
    return 0;
}
