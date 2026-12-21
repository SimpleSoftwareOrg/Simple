#ifndef LIB_VIEW_A2UI_TESTS_A2UI_PEER_TREE_PRIV_H
#define LIB_VIEW_A2UI_TESTS_A2UI_PEER_TREE_PRIV_H

#include "lib/view/a2ui/tests/a2ui_peer.h"

enum {
    TREE_MAX_DEPTH = 16,
    TREE_MAX_SEGS = 16,
    TREE_PULL_ROOM = 1024
};

typedef struct tree_seg_t {
    char text[PEER_STR_CAP];
    size_t len;
} tree_seg_t;

typedef struct tree_replace_t {
    uint32_t parent_id;
    uint32_t prev_id;
    uint32_t old_id;
    uint32_t new_id;
} tree_replace_t;

typedef struct arr_lookup_t {
    uint32_t child_id;
    uint32_t prev_id;
    size_t len;
} arr_lookup_t;

bool peer_tree_is_primitive(peer_node_kind_t kind);
bool peer_tree_copy_bytes(char *dst, size_t *dst_len, size_t cap, core_str_t src);
uint32_t peer_tree_alloc_node(peer_state_t *peer, peer_node_kind_t kind);
void peer_tree_free_subtree(peer_state_t *peer, uint32_t root_id);
bool peer_tree_seg_digits(core_str_t seg);
bool peer_tree_seg_index(core_str_t seg, size_t *out_index);
bool peer_tree_parse_path(core_str_t path, tree_seg_t *out_segs, size_t *out_count);
void peer_tree_append_child(peer_state_t *peer, uint32_t parent_id, uint32_t child_id);
uint32_t peer_tree_find_obj(const peer_state_t *peer, uint32_t parent_id, core_str_t key, uint32_t *out_prev);
arr_lookup_t peer_tree_find_arr(const peer_state_t *peer, uint32_t parent_id, size_t target_idx);
bool peer_tree_pad_array(peer_state_t *peer, uint32_t arr_id, size_t target_len);
void peer_tree_replace_link(peer_state_t *peer, tree_replace_t repl);
uint32_t peer_tree_parse_json(peer_state_t *peer, core_str_t json_val);

#endif
