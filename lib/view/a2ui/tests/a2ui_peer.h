#ifndef LIB_VIEW_A2UI_TESTS_A2UI_PEER_H
#define LIB_VIEW_A2UI_TESTS_A2UI_PEER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/a2ui/a2ui.h"

enum {
    PEER_MAX_COMPS = 8,
    PEER_MAX_PROPS = 8,
    PEER_MAX_NODES = 128,
    PEER_STR_CAP = 64,
    PEER_VAL_CAP = 192,
    PEER_NO_NODE = 65535u
};

typedef enum peer_node_kind_t {
    PEER_NULL = 0,
    PEER_BOOL,
    PEER_NUMBER,
    PEER_STRING,
    PEER_OBJECT,
    PEER_ARRAY
} peer_node_kind_t;

typedef struct peer_prop_t {
    char key[PEER_STR_CAP];
    size_t key_len;
    char val[PEER_VAL_CAP];
    size_t val_len;
} peer_prop_t;

typedef struct peer_comp_t {
    bool present;
    char comp_id[PEER_STR_CAP];
    size_t comp_id_len;
    char type[PEER_STR_CAP];
    size_t type_len;
    peer_prop_t props[PEER_MAX_PROPS];
    size_t prop_count;
} peer_comp_t;

typedef struct peer_node_t {
    bool used;
    peer_node_kind_t kind;
    char key[PEER_STR_CAP];
    size_t key_len;
    char scalar[PEER_VAL_CAP];
    size_t scalar_len;
    uint32_t first_child;
    uint32_t next_sibling;
} peer_node_t;

typedef struct peer_state_t {
    bool surface_alive;
    peer_comp_t comps[PEER_MAX_COMPS];
    bool has_root_data;
    uint32_t root_data;
    peer_node_t nodes[PEER_MAX_NODES];
} peer_state_t;

__attribute__((warn_unused_result)) bool peer_apply_data_value(peer_state_t *peer, bool has_path, core_str_t path, core_str_t json_val);
__attribute__((warn_unused_result)) bool peer_apply_all(peer_state_t *peer, core_str_t bytes);
__attribute__((warn_unused_result)) bool peer_from_surface(peer_state_t *peer, const a2ui_view_surface_t *surface);
__attribute__((warn_unused_result)) bool peer_equals(const peer_state_t *left, const peer_state_t *right);
__attribute__((warn_unused_result)) bool peer_all_reachable_from_root(const peer_state_t *peer);

#endif
