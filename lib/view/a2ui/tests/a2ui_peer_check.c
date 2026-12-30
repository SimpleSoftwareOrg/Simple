#include "lib/fmt/jpull/jpull.h"
#include "lib/view/a2ui/tests/a2ui_peer.h"

enum {
    CHECK_PULL_ROOM = 1024
};

typedef struct reach_ctx_t {
    const peer_state_t *peer;
    bool reached[PEER_MAX_COMPS];
    size_t queue[PEER_MAX_COMPS];
    size_t head;
    size_t tail;
} reach_ctx_t;

typedef struct node_pair_t {
    uint32_t left_id;
    uint32_t right_id;
} node_pair_t;

static jpull_t check_pull;
static unsigned char check_pull_room[CHECK_PULL_ROOM];
static reach_ctx_t reach_ctx;
static node_pair_t eq_stack[PEER_MAX_NODES];

static bool find_comp_slot(const peer_state_t *peer, core_str_t comp_id, size_t *out_slot) {
    for (size_t index = 0u; index < PEER_MAX_COMPS; index++) {
        core_str_t existing = {peer->comps[index].comp_id, peer->comps[index].comp_id_len};
        if (peer->comps[index].present && core_str_eq(existing, comp_id)) {
            *out_slot = index;
            return true;
        }
    }
    return false;
}

static bool find_prop(const peer_comp_t *comp, core_str_t key, size_t *out_slot) {
    for (size_t index = 0u; index < comp->prop_count; index++) {
        if (core_str_eq((core_str_t){comp->props[index].key, comp->props[index].key_len}, key)) {
            *out_slot = index;
            return true;
        }
    }
    return false;
}

static size_t count_present_comps(const peer_state_t *peer) {
    size_t count = 0u;
    for (size_t index = 0u; index < PEER_MAX_COMPS; index++) {
        count += peer->comps[index].present ? 1u : 0u;
    }
    return count;
}

static bool comp_equal(const peer_comp_t *left, const peer_comp_t *right) {
    if (!core_str_eq((core_str_t){left->type, left->type_len}, (core_str_t){right->type, right->type_len}) ||
        left->prop_count != right->prop_count) {
        return false;
    }
    for (size_t index = 0u; index < left->prop_count; index++) {
        size_t match = 0u;
        core_str_t key = {left->props[index].key, left->props[index].key_len};
        if (!find_prop(right, key, &match) ||
            !core_str_eq((core_str_t){left->props[index].val, left->props[index].val_len},
                         (core_str_t){right->props[match].val, right->props[match].val_len})) {
            return false;
        }
    }
    return true;
}

static bool comps_equal(const peer_state_t *left, const peer_state_t *right) {
    for (size_t index = 0u; index < PEER_MAX_COMPS; index++) {
        size_t match = 0u;
        if (!left->comps[index].present) {
            continue;
        }
        core_str_t comp_id = {left->comps[index].comp_id, left->comps[index].comp_id_len};
        if (!find_comp_slot(right, comp_id, &match) || !comp_equal(&left->comps[index], &right->comps[match])) {
            return false;
        }
    }
    return true;
}

static size_t count_children(const peer_state_t *peer, uint32_t parent_id) {
    size_t count = 0u;
    uint32_t cur = peer->nodes[parent_id].first_child;
    while (cur != PEER_NO_NODE) {
        count++;
        cur = peer->nodes[cur].next_sibling;
    }
    return count;
}

static uint32_t find_child_by_key(const peer_state_t *peer, uint32_t parent_id, core_str_t key) {
    uint32_t cur = peer->nodes[parent_id].first_child;
    while (cur != PEER_NO_NODE) {
        if (core_str_eq((core_str_t){peer->nodes[cur].key, peer->nodes[cur].key_len}, key)) {
            return cur;
        }
        cur = peer->nodes[cur].next_sibling;
    }
    return PEER_NO_NODE;
}

typedef struct peer_eq_ctx_t {
    const peer_state_t *left;
    const peer_state_t *right;
    size_t top;
} peer_eq_ctx_t;

static bool push_eq_pair(peer_eq_ctx_t *ctx, uint32_t left_id, uint32_t right_id) {
    if (ctx->top >= PEER_MAX_NODES) {
        return false;
    }
    eq_stack[ctx->top] = (node_pair_t){left_id, right_id};
    ctx->top++;
    return true;
}

static bool push_array_pairs(peer_eq_ctx_t *ctx, uint32_t left_id, uint32_t right_id) {
    uint32_t left_child = ctx->left->nodes[left_id].first_child;
    uint32_t right_child = ctx->right->nodes[right_id].first_child;
    while (left_child != PEER_NO_NODE && right_child != PEER_NO_NODE) {
        if (!push_eq_pair(ctx, left_child, right_child)) {
            return false;
        }
        left_child = ctx->left->nodes[left_child].next_sibling;
        right_child = ctx->right->nodes[right_child].next_sibling;
    }
    return left_child == PEER_NO_NODE && right_child == PEER_NO_NODE;
}

static bool push_object_pairs(peer_eq_ctx_t *ctx, uint32_t left_id, uint32_t right_id) {
    if (count_children(ctx->left, left_id) != count_children(ctx->right, right_id)) {
        return false;
    }
    uint32_t left_child = ctx->left->nodes[left_id].first_child;
    while (left_child != PEER_NO_NODE) {
        core_str_t key = {ctx->left->nodes[left_child].key, ctx->left->nodes[left_child].key_len};
        uint32_t right_child = find_child_by_key(ctx->right, right_id, key);
        if (right_child == PEER_NO_NODE || !push_eq_pair(ctx, left_child, right_child)) {
            return false;
        }
        left_child = ctx->left->nodes[left_child].next_sibling;
    }
    return true;
}

static bool compare_node_pair(peer_eq_ctx_t *ctx, node_pair_t pair) {
    const peer_node_t *lnode = &ctx->left->nodes[pair.left_id];
    const peer_node_t *rnode = &ctx->right->nodes[pair.right_id];
    if (lnode->kind != rnode->kind) {
        return false;
    }
    if (lnode->kind == PEER_ARRAY) {
        return push_array_pairs(ctx, pair.left_id, pair.right_id);
    }
    if (lnode->kind == PEER_OBJECT) {
        return push_object_pairs(ctx, pair.left_id, pair.right_id);
    }
    if (lnode->kind == PEER_NULL) {
        return true;
    }
    return core_str_eq((core_str_t){lnode->scalar, lnode->scalar_len},
                       (core_str_t){rnode->scalar, rnode->scalar_len});
}

static bool is_empty_object(const peer_state_t *peer) {
    return !peer->has_root_data ||
           (peer->nodes[peer->root_data].kind == PEER_OBJECT && peer->nodes[peer->root_data].first_child == PEER_NO_NODE);
}

static bool data_trees_equal(const peer_state_t *left, const peer_state_t *right) {
    if (!left->has_root_data || !right->has_root_data) {
        return is_empty_object(left) && is_empty_object(right);
    }
    peer_eq_ctx_t ctx = {left, right, 0u};
    if (!push_eq_pair(&ctx, left->root_data, right->root_data)) return false;
    while (ctx.top > 0u) {
        ctx.top--;
        if (!compare_node_pair(&ctx, eq_stack[ctx.top])) {
            return false;
        }
    }
    return true;
}

bool peer_equals(const peer_state_t *left, const peer_state_t *right) {
    if (left->surface_alive != right->surface_alive || count_present_comps(left) != count_present_comps(right)) {
        return false;
    }
    return comps_equal(left, right) && data_trees_equal(left, right);
}

static void enqueue_child(reach_ctx_t *ctx, core_str_t child_id) {
    size_t child_slot = 0u;
    if (find_comp_slot(ctx->peer, child_id, &child_slot) && !ctx->reached[child_slot]) {
        ctx->reached[child_slot] = true;
        ctx->queue[ctx->tail] = child_slot;
        ctx->tail++;
    }
}

static void enqueue_prop_refs(reach_ctx_t *ctx, const peer_prop_t *prop) {
    jpull_tok_t tok;
    core_str_t key = {prop->key, prop->key_len};
    core_str_t val = {prop->val, prop->val_len};
    if (!jpull_init(&check_pull, check_pull_room, sizeof check_pull_room, NULL) ||
        !jpull_feed(&check_pull, val, true)) {
        return;
    }
    if (core_str_eq(key, core_str_from_cstr("child")) && jpull_next(&check_pull, &tok) == JP_STRING) {
        enqueue_child(ctx, tok.text);
    } else if (core_str_eq(key, core_str_from_cstr("children")) && jpull_next(&check_pull, &tok) == JP_BEGIN_ARR) {
        while (jpull_next(&check_pull, &tok) == JP_STRING) {
            enqueue_child(ctx, tok.text);
        }
    }
}

static bool all_marked(const peer_state_t *peer, const bool *reached) {
    for (size_t index = 0u; index < PEER_MAX_COMPS; index++) {
        if (peer->comps[index].present && !reached[index]) {
            return false;
        }
    }
    return true;
}

bool peer_all_reachable_from_root(const peer_state_t *peer) {
    size_t root_slot = 0u;
    if (!find_comp_slot(peer, core_str_from_cstr("root"), &root_slot)) {
        return false;
    }
    reach_ctx = (reach_ctx_t){peer, {false}, {0u}, 0u, 1u};
    reach_ctx.reached[root_slot] = true;
    reach_ctx.queue[0] = root_slot;
    while (reach_ctx.head < reach_ctx.tail) {
        const peer_comp_t *comp = &peer->comps[reach_ctx.queue[reach_ctx.head]];
        reach_ctx.head++;
        for (size_t index = 0u; index < comp->prop_count; index++) {
            enqueue_prop_refs(&reach_ctx, &comp->props[index]);
        }
    }
    return all_marked(peer, reach_ctx.reached);
}
