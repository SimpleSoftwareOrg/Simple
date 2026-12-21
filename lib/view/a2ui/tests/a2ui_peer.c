#include <string.h>

#include "lib/fmt/jpull/jpull.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/a2ui/tests/a2ui_peer.h"

enum {
    PEER_PULL_ROOM = 1024
};

typedef struct peer_out_t {
    char *buf;
    size_t cap;
} peer_out_t;

typedef struct peer_data_msg_t {
    size_t path_len;
    bool has_path;
    core_str_t val_str;
    bool has_val;
} peer_data_msg_t;

static jpull_t line_pull;
static unsigned char line_pull_room[PEER_PULL_ROOM];
static peer_comp_t temp_comp;
static char shared_val_buf[PEER_VAL_CAP];
static char shared_skip_buf[PEER_VAL_CAP];
static char shared_path_buf[PEER_STR_CAP];
static char shared_key_buf[PEER_STR_CAP];

static bool copy_exact(char *dst, size_t *dst_len, size_t cap, core_str_t src) {
    if (src.len > cap) {
        return false;
    }
    if (src.len > 0u) {
        memcpy(dst, src.ptr, src.len);
    }
    *dst_len = src.len;
    return true;
}

static bool write_struct_tok(json_writer_t *writer, jpull_kind_t kind) {
    if (kind == JP_BEGIN_OBJ) {
        json_w_begin_object(writer);
    } else if (kind == JP_END_OBJ) {
        json_w_end_object(writer);
    } else if (kind == JP_BEGIN_ARR) {
        json_w_begin_array(writer);
    } else if (kind == JP_END_ARR) {
        json_w_end_array(writer);
    } else {
        return false;
    }
    return json_w_ok(writer);
}

static bool write_scalar_tok(json_writer_t *writer, const jpull_tok_t *tok) {
    if (tok->kind == JP_KEY) {
        json_w_key(writer, tok->text);
    } else if (tok->kind == JP_STRING) {
        json_w_string(writer, tok->text);
    } else if (tok->kind == JP_NUMBER) {
        json_w_number_text(writer, tok->text);
    } else if (tok->kind == JP_TRUE || tok->kind == JP_FALSE) {
        json_w_bool(writer, tok->kind == JP_TRUE);
    } else if (tok->kind == JP_NULL) {
        json_w_null(writer);
    } else {
        return false;
    }
    return json_w_ok(writer);
}

static bool write_tok(json_writer_t *writer, const jpull_tok_t *tok) {
    return write_struct_tok(writer, tok->kind) || write_scalar_tok(writer, tok);
}

static size_t step_depth(size_t depth, jpull_kind_t kind) {
    if (kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR) {
        return depth + 1u;
    }
    if (kind == JP_END_OBJ || kind == JP_END_ARR) {
        return depth - 1u;
    }
    return depth;
}

static bool capture_value(jpull_t *pull, const jpull_tok_t *first_tok, peer_out_t out, core_str_t *out_str) {
    core_buf_t buf;
    json_writer_t writer;
    if (!core_buf_init(&buf, out.buf, out.cap) || !json_w_init(&writer, &buf) || !write_tok(&writer, first_tok)) {
        return false;
    }
    size_t depth = step_depth(0u, first_tok->kind);
    while (depth > 0u) {
        jpull_tok_t tok;
        jpull_kind_t kind = jpull_next(pull, &tok);
        if (kind == JP_ERROR || kind == JP_END || kind == JP_NEED_MORE || !write_tok(&writer, &tok)) {
            return false;
        }
        depth = step_depth(depth, kind);
    }
    *out_str = core_buf_str(&buf);
    return json_w_done(&writer);
}

static bool skip_next_value(jpull_t *pull) {
    jpull_tok_t tok;
    core_str_t unused;
    peer_out_t out = {shared_skip_buf, sizeof shared_skip_buf};
    return jpull_next(pull, &tok) != JP_ERROR && capture_value(pull, &tok, out, &unused);
}

static bool find_comp(const peer_state_t *peer, core_str_t comp_id, size_t *out_slot) {
    for (size_t index = 0u; index < PEER_MAX_COMPS; index++) {
        core_str_t existing = {peer->comps[index].comp_id, peer->comps[index].comp_id_len};
        if (peer->comps[index].present && core_str_eq(existing, comp_id)) {
            *out_slot = index;
            return true;
        }
    }
    return false;
}

static bool upsert_comp(peer_state_t *peer, const peer_comp_t *comp) {
    size_t slot = 0u;
    if (find_comp(peer, (core_str_t){comp->comp_id, comp->comp_id_len}, &slot)) {
        peer->comps[slot] = *comp;
        return true;
    }
    for (size_t index = 0u; index < PEER_MAX_COMPS; index++) {
        if (!peer->comps[index].present) {
            peer->comps[index] = *comp;
            return true;
        }
    }
    return false;
}

static bool add_comp_prop(peer_comp_t *comp, core_str_t key, core_str_t val) {
    if (comp->prop_count >= PEER_MAX_PROPS) {
        return false;
    }
    peer_prop_t *prop = &comp->props[comp->prop_count];
    if (!copy_exact(prop->key, &prop->key_len, PEER_STR_CAP, key) ||
        !copy_exact(prop->val, &prop->val_len, PEER_VAL_CAP, val)) {
        return false;
    }
    comp->prop_count++;
    return true;
}

static bool parse_comp_member(peer_comp_t *comp, jpull_t *pull, core_str_t key) {
    jpull_tok_t val_tok;
    if (jpull_next(pull, &val_tok) == JP_ERROR) {
        return false;
    }
    if (core_str_eq(key, core_str_from_cstr("id"))) {
        return val_tok.kind == JP_STRING && copy_exact(comp->comp_id, &comp->comp_id_len, PEER_STR_CAP, val_tok.text);
    }
    if (core_str_eq(key, core_str_from_cstr("component"))) {
        return val_tok.kind == JP_STRING && copy_exact(comp->type, &comp->type_len, PEER_STR_CAP, val_tok.text);
    }
    core_str_t compact;
    peer_out_t out = {shared_val_buf, sizeof shared_val_buf};
    return capture_value(pull, &val_tok, out, &compact) && add_comp_prop(comp, key, compact);
}

static bool parse_one_component(peer_state_t *peer, jpull_t *pull) {
    memset(&temp_comp, 0, sizeof temp_comp);
    temp_comp.present = true;
    for (;;) {
        jpull_tok_t tok;
        jpull_kind_t kind = jpull_next(pull, &tok);
        if (kind == JP_END_OBJ) {
            return temp_comp.comp_id_len > 0u && temp_comp.type_len > 0u && upsert_comp(peer, &temp_comp);
        }
        size_t key_len = 0u;
        if (kind != JP_KEY || !copy_exact(shared_key_buf, &key_len, sizeof shared_key_buf, tok.text) ||
            !parse_comp_member(&temp_comp, pull, (core_str_t){shared_key_buf, key_len})) {
            return false;
        }
    }
}

static bool parse_components_array(peer_state_t *peer, jpull_t *pull) {
    jpull_tok_t tok;
    if (jpull_next(pull, &tok) != JP_BEGIN_ARR) {
        return false;
    }
    for (;;) {
        jpull_kind_t elem_kind = jpull_next(pull, &tok);
        if (elem_kind == JP_END_ARR) {
            return true;
        }
        if (elem_kind != JP_BEGIN_OBJ || !parse_one_component(peer, pull)) {
            return false;
        }
    }
}

static bool parse_update_components(peer_state_t *peer, jpull_t *pull) {
    jpull_tok_t tok;
    if (jpull_next(pull, &tok) != JP_BEGIN_OBJ) {
        return false;
    }
    for (;;) {
        jpull_kind_t kind = jpull_next(pull, &tok);
        if (kind == JP_END_OBJ) {
            return true;
        }
        if (kind != JP_KEY) {
            return false;
        }
        bool is_list = core_str_eq(tok.text, core_str_from_cstr("components"));
        if (!(is_list ? parse_components_array(peer, pull) : skip_next_value(pull))) {
            return false;
        }
    }
}

static bool parse_data_member(peer_data_msg_t *msg, jpull_t *pull, core_str_t key) {
    jpull_tok_t tok;
    if (core_str_eq(key, core_str_from_cstr("path"))) {
        msg->has_path = true;
        return jpull_next(pull, &tok) == JP_STRING &&
               copy_exact(shared_path_buf, &msg->path_len, sizeof shared_path_buf, tok.text);
    }
    if (core_str_eq(key, core_str_from_cstr("value"))) {
        peer_out_t out = {shared_val_buf, sizeof shared_val_buf};
        msg->has_val = true;
        return jpull_next(pull, &tok) != JP_ERROR && capture_value(pull, &tok, out, &msg->val_str);
    }
    return skip_next_value(pull);
}

static bool parse_update_data(peer_state_t *peer, jpull_t *pull) {
    peer_data_msg_t msg = {0u, false, {NULL, 0u}, false};
    jpull_tok_t tok;
    if (jpull_next(pull, &tok) != JP_BEGIN_OBJ) {
        return false;
    }
    for (;;) {
        jpull_kind_t kind = jpull_next(pull, &tok);
        if (kind == JP_END_OBJ) {
            return msg.has_val &&
                   peer_apply_data_value(peer, msg.has_path, (core_str_t){shared_path_buf, msg.path_len}, msg.val_str);
        }
        if (kind != JP_KEY || !parse_data_member(&msg, pull, tok.text)) {
            return false;
        }
    }
}

static bool handle_update_components(peer_state_t *peer, jpull_t *pull) {
    size_t root_slot = 0u;
    if (!peer->surface_alive || !parse_update_components(peer, pull)) {
        return false;
    }
    return find_comp(peer, core_str_from_cstr("root"), &root_slot) && peer_all_reachable_from_root(peer);
}

static bool handle_create_surface(peer_state_t *peer, jpull_t *pull) {
    if (peer->surface_alive) {
        return false;
    }
    peer->surface_alive = true;
    return skip_next_value(pull);
}

static bool dispatch_top_key(peer_state_t *peer, jpull_t *pull, core_str_t key) {
    jpull_tok_t tok;
    if (core_str_eq(key, core_str_from_cstr("version"))) {
        return jpull_next(pull, &tok) == JP_STRING;
    }
    if (core_str_eq(key, core_str_from_cstr("createSurface"))) {
        return handle_create_surface(peer, pull);
    }
    if (core_str_eq(key, core_str_from_cstr("deleteSurface"))) {
        memset(peer, 0, sizeof *peer);
        peer->root_data = PEER_NO_NODE;
        return skip_next_value(pull);
    }
    if (core_str_eq(key, core_str_from_cstr("updateComponents"))) {
        return handle_update_components(peer, pull);
    }
    return core_str_eq(key, core_str_from_cstr("updateDataModel")) && parse_update_data(peer, pull);
}

static bool peer_apply_line(peer_state_t *peer, core_str_t line) {
    jpull_tok_t tok;
    if (!jpull_init(&line_pull, line_pull_room, sizeof line_pull_room, NULL) || !jpull_feed(&line_pull, line, true) ||
        jpull_next(&line_pull, &tok) != JP_BEGIN_OBJ) {
        return false;
    }
    for (;;) {
        jpull_kind_t kind = jpull_next(&line_pull, &tok);
        if (kind == JP_END_OBJ) {
            return jpull_next(&line_pull, &tok) == JP_END;
        }
        if (kind != JP_KEY || !dispatch_top_key(peer, &line_pull, tok.text)) {
            return false;
        }
    }
}

bool peer_apply_all(peer_state_t *peer, core_str_t bytes) {
    while (bytes.len > 0u) {
        core_str_t line;
        core_str_t rest;
        if (!core_str_split_once(bytes, core_str_from_cstr("\n"), &line, &rest) || !peer_apply_line(peer, line)) {
            return false;
        }
        bytes = rest;
    }
    return true;
}

static bool add_surface_comp(peer_state_t *peer, const a2ui_view_surface_t *surface, const a2ui_view_comp_t *src) {
    memset(&temp_comp, 0, sizeof temp_comp);
    temp_comp.present = true;
    if (!copy_exact(temp_comp.comp_id, &temp_comp.comp_id_len, PEER_STR_CAP, src->comp_id) ||
        !copy_exact(temp_comp.type, &temp_comp.type_len, PEER_STR_CAP, src->type)) {
        return false;
    }
    for (size_t prop_idx = 0u; prop_idx < src->prop_count; prop_idx++) {
        const a2ui_view_prop_t *prop = &surface->mem.props[src->prop_start + prop_idx];
        if (!add_comp_prop(&temp_comp, prop->key, prop->json)) {
            return false;
        }
    }
    return upsert_comp(peer, &temp_comp);
}

bool peer_from_surface(peer_state_t *peer, const a2ui_view_surface_t *surface) {
    memset(peer, 0, sizeof *peer);
    peer->surface_alive = true;
    peer->root_data = PEER_NO_NODE;
    for (size_t index = 0u; index < surface->comp_count; index++) {
        if (!add_surface_comp(peer, surface, &surface->mem.comps[index])) {
            return false;
        }
    }
    for (size_t index = 0u; index < surface->data_count; index++) {
        const a2ui_view_data_t *entry = &surface->mem.data[index];
        if (!peer_apply_data_value(peer, true, entry->path, entry->json)) {
            return false;
        }
    }
    return true;
}
