#include "lib/view/a2ui/tests/a2ui_peer_tree_priv.h"

static tree_seg_t parsed_segs[TREE_MAX_SEGS];
static peer_state_t saved_peer;

static uint32_t create_child_container(peer_state_t *peer, core_str_t next_seg) {
    return peer_tree_alloc_node(peer, peer_tree_seg_digits(next_seg) ? PEER_ARRAY : PEER_OBJECT);
}

static uint32_t replace_null_arr_child(peer_state_t *peer, uint32_t parent_id, arr_lookup_t found, core_str_t next_seg) {
    uint32_t repl_id = create_child_container(peer, next_seg);
    if (repl_id == PEER_NO_NODE) {
        return PEER_NO_NODE;
    }
    peer_tree_replace_link(peer, (tree_replace_t){parent_id, found.prev_id, found.child_id, repl_id});
    return repl_id;
}

static uint32_t replace_null_obj_child(peer_state_t *peer, tree_replace_t link, core_str_t seg, core_str_t next_seg) {
    uint32_t repl_id = create_child_container(peer, next_seg);
    if (repl_id == PEER_NO_NODE ||
        !peer_tree_copy_bytes(peer->nodes[repl_id].key, &peer->nodes[repl_id].key_len, PEER_STR_CAP, seg)) {
        return PEER_NO_NODE;
    }
    link.new_id = repl_id;
    peer_tree_replace_link(peer, link);
    return repl_id;
}

static bool descend_set_array(peer_state_t *peer, uint32_t *cur_id, core_str_t seg, core_str_t next_seg) {
    size_t idx = 0u;
    if (!peer_tree_seg_index(seg, &idx)) {
        return false;
    }
    arr_lookup_t found = peer_tree_find_arr(peer, *cur_id, idx);
    uint32_t child = found.child_id;
    if (child == PEER_NO_NODE) {
        child = create_child_container(peer, next_seg);
        if (child == PEER_NO_NODE || !peer_tree_pad_array(peer, *cur_id, idx)) {
            return false;
        }
        peer_tree_append_child(peer, *cur_id, child);
    } else if (peer->nodes[child].kind == PEER_NULL) {
        child = replace_null_arr_child(peer, *cur_id, found, next_seg);
    }
    *cur_id = child;
    return child != PEER_NO_NODE;
}

static bool descend_set_object(peer_state_t *peer, uint32_t *cur_id, core_str_t seg, core_str_t next_seg) {
    uint32_t prev_id = PEER_NO_NODE;
    uint32_t child = peer_tree_find_obj(peer, *cur_id, seg, &prev_id);
    if (child == PEER_NO_NODE) {
        child = create_child_container(peer, next_seg);
        if (child == PEER_NO_NODE ||
            !peer_tree_copy_bytes(peer->nodes[child].key, &peer->nodes[child].key_len, PEER_STR_CAP, seg)) {
            return false;
        }
        peer_tree_append_child(peer, *cur_id, child);
    } else if (peer->nodes[child].kind == PEER_NULL) {
        child = replace_null_obj_child(peer, (tree_replace_t){*cur_id, prev_id, child, PEER_NO_NODE}, seg, next_seg);
    }
    *cur_id = child;
    return child != PEER_NO_NODE;
}

static bool descend_set(peer_state_t *peer, uint32_t *cur_id, core_str_t seg, core_str_t next_seg) {
    peer_node_kind_t kind = peer->nodes[*cur_id].kind;
    if (peer_tree_is_primitive(kind)) {
        return false;
    }
    return (kind == PEER_ARRAY) ? descend_set_array(peer, cur_id, seg, next_seg)
                                : descend_set_object(peer, cur_id, seg, next_seg);
}

static bool assign_final_array(peer_state_t *peer, uint32_t parent_id, size_t arr_idx, uint32_t new_id) {
    arr_lookup_t found = peer_tree_find_arr(peer, parent_id, arr_idx);
    if (found.child_id != PEER_NO_NODE) {
        peer_tree_replace_link(peer, (tree_replace_t){parent_id, found.prev_id, found.child_id, new_id});
        return true;
    }
    if (!peer_tree_pad_array(peer, parent_id, arr_idx)) {
        peer_tree_free_subtree(peer, new_id);
        return false;
    }
    peer_tree_append_child(peer, parent_id, new_id);
    return true;
}

static bool assign_final_object(peer_state_t *peer, uint32_t parent_id, core_str_t seg, uint32_t new_id) {
    uint32_t prev_id = PEER_NO_NODE;
    uint32_t existing = peer_tree_find_obj(peer, parent_id, seg, &prev_id);
    if (!peer_tree_copy_bytes(peer->nodes[new_id].key, &peer->nodes[new_id].key_len, PEER_STR_CAP, seg)) {
        peer_tree_free_subtree(peer, new_id);
        return false;
    }
    if (existing != PEER_NO_NODE) {
        peer_tree_replace_link(peer, (tree_replace_t){parent_id, prev_id, existing, new_id});
        return true;
    }
    peer_tree_append_child(peer, parent_id, new_id);
    return true;
}

static bool assign_final(peer_state_t *peer, uint32_t parent_id, core_str_t seg, core_str_t json_val) {
    peer_node_kind_t kind = peer->nodes[parent_id].kind;
    size_t arr_idx = 0u;
    if (peer_tree_is_primitive(kind) || (kind == PEER_ARRAY && !peer_tree_seg_index(seg, &arr_idx))) {
        return false;
    }
    uint32_t new_id = peer_tree_parse_json(peer, json_val);
    if (new_id == PEER_NO_NODE) {
        return false;
    }
    return (kind == PEER_ARRAY) ? assign_final_array(peer, parent_id, arr_idx, new_id)
                                : assign_final_object(peer, parent_id, seg, new_id);
}

static bool step_null_parent(peer_state_t *peer, uint32_t *cur, core_str_t seg) {
    peer_node_kind_t kind = peer->nodes[*cur].kind;
    if (kind == PEER_NULL) {
        *cur = PEER_NO_NODE;
        return true;
    }
    if (peer_tree_is_primitive(kind)) {
        return false;
    }
    if (kind == PEER_ARRAY) {
        size_t idx = 0u;
        if (!peer_tree_seg_index(seg, &idx)) {
            return false;
        }
        *cur = peer_tree_find_arr(peer, *cur, idx).child_id;
        return true;
    }
    *cur = peer_tree_find_obj(peer, *cur, seg, NULL);
    return true;
}

static bool null_final_array(peer_state_t *peer, uint32_t parent_id, core_str_t last) {
    size_t idx = 0u;
    if (!peer_tree_seg_index(last, &idx)) {
        return true;
    }
    arr_lookup_t found = peer_tree_find_arr(peer, parent_id, idx);
    if (found.child_id == PEER_NO_NODE) {
        return true;
    }
    uint32_t null_id = peer_tree_alloc_node(peer, PEER_NULL);
    if (null_id == PEER_NO_NODE) {
        return false;
    }
    peer_tree_replace_link(peer, (tree_replace_t){parent_id, found.prev_id, found.child_id, null_id});
    return true;
}

static bool null_final_object(peer_state_t *peer, uint32_t parent_id, core_str_t last) {
    uint32_t prev_id = PEER_NO_NODE;
    uint32_t existing = peer_tree_find_obj(peer, parent_id, last, &prev_id);
    if (existing == PEER_NO_NODE) {
        return true;
    }
    if (prev_id == PEER_NO_NODE) {
        peer->nodes[parent_id].first_child = peer->nodes[existing].next_sibling;
    } else {
        peer->nodes[prev_id].next_sibling = peer->nodes[existing].next_sibling;
    }
    peer_tree_free_subtree(peer, existing);
    return true;
}

static bool apply_null_path(peer_state_t *peer, size_t seg_count) {
    if (!peer->has_root_data) {
        return true;
    }
    uint32_t cur = peer->root_data;
    for (size_t seg_idx = 0u; seg_idx + 1u < seg_count; seg_idx++) {
        if (!step_null_parent(peer, &cur, (core_str_t){parsed_segs[seg_idx].text, parsed_segs[seg_idx].len})) {
            return false;
        }
        if (cur == PEER_NO_NODE) {
            return true;
        }
    }
    core_str_t last = {parsed_segs[seg_count - 1u].text, parsed_segs[seg_count - 1u].len};
    peer_node_kind_t kind = peer->nodes[cur].kind;
    if (peer_tree_is_primitive(kind)) {
        return true;
    }
    return (kind == PEER_ARRAY) ? null_final_array(peer, cur, last) : null_final_object(peer, cur, last);
}

static bool replace_whole_model(peer_state_t *peer, core_str_t json_val) {
    if (peer->has_root_data) {
        peer_tree_free_subtree(peer, peer->root_data);
        peer->has_root_data = false;
        peer->root_data = PEER_NO_NODE;
    }
    uint32_t new_root = core_str_eq(json_val, core_str_from_cstr("null"))
                            ? peer_tree_alloc_node(peer, PEER_OBJECT)
                            : peer_tree_parse_json(peer, json_val);
    if (new_root == PEER_NO_NODE) {
        return false;
    }
    peer->root_data = new_root;
    peer->has_root_data = true;
    return true;
}

static bool apply_set_path(peer_state_t *peer, size_t seg_count, core_str_t json_val) {
    if (!peer->has_root_data) {
        uint32_t root_id = peer_tree_alloc_node(peer, PEER_OBJECT);
        if (root_id == PEER_NO_NODE) {
            return false;
        }
        peer->root_data = root_id;
        peer->has_root_data = true;
    }
    uint32_t cur = peer->root_data;
    for (size_t seg_idx = 0u; seg_idx + 1u < seg_count; seg_idx++) {
        core_str_t seg = {parsed_segs[seg_idx].text, parsed_segs[seg_idx].len};
        core_str_t next_seg = {parsed_segs[seg_idx + 1u].text, parsed_segs[seg_idx + 1u].len};
        if (!descend_set(peer, &cur, seg, next_seg)) {
            return false;
        }
    }
    core_str_t last = {parsed_segs[seg_count - 1u].text, parsed_segs[seg_count - 1u].len};
    return assign_final(peer, cur, last, json_val);
}

static bool apply_set_atomic(peer_state_t *peer, size_t seg_count, core_str_t json_val) {
    saved_peer = *peer;
    bool applied = apply_set_path(peer, seg_count, json_val);
    if (!applied) {
        *peer = saved_peer;
    }
    return applied;
}

bool peer_apply_data_value(peer_state_t *peer, bool has_path, core_str_t path, core_str_t json_val) {
    size_t seg_count = 0u;
    if (!has_path || path.len == 0u || core_str_eq(path, core_str_from_cstr("/"))) {
        return replace_whole_model(peer, json_val);
    }
    if (!peer_tree_parse_path(path, parsed_segs, &seg_count)) {
        return false;
    }
    if (seg_count == 0u) {
        return replace_whole_model(peer, json_val);
    }
    if (core_str_eq(json_val, core_str_from_cstr("null"))) {
        return apply_null_path(peer, seg_count);
    }
    return apply_set_atomic(peer, seg_count, json_val);
}
