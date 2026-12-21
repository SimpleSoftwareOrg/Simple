#include <string.h>

#include "lib/fmt/jpull/jpull.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/a2ui/tests/a2ui_peer_tree_priv.h"

typedef struct parse_ctx_t {
    peer_state_t *peer;
    uint32_t stack[TREE_MAX_DEPTH];
    size_t depth;
    char pending_key[PEER_STR_CAP];
    size_t pending_key_len;
    bool has_pending_key;
    uint32_t root_id;
} parse_ctx_t;

static jpull_t tree_pull;
static unsigned char tree_pull_room[TREE_PULL_ROOM];
static uint32_t free_stack[PEER_MAX_NODES];
static parse_ctx_t parse_ctx;

bool peer_tree_is_primitive(peer_node_kind_t kind) {
    return kind != PEER_OBJECT && kind != PEER_ARRAY;
}

bool peer_tree_copy_bytes(char *dst, size_t *dst_len, size_t cap, core_str_t src) {
    if (src.len > cap) {
        return false;
    }
    if (src.len > 0u) {
        memcpy(dst, src.ptr, src.len);
    }
    *dst_len = src.len;
    return true;
}

uint32_t peer_tree_alloc_node(peer_state_t *peer, peer_node_kind_t kind) {
    for (uint32_t index = 0u; index < PEER_MAX_NODES; index++) {
        if (!peer->nodes[index].used) {
            memset(&peer->nodes[index], 0, sizeof peer->nodes[index]);
            peer->nodes[index].used = true;
            peer->nodes[index].kind = kind;
            peer->nodes[index].first_child = PEER_NO_NODE;
            peer->nodes[index].next_sibling = PEER_NO_NODE;
            return index;
        }
    }
    return PEER_NO_NODE;
}

void peer_tree_free_subtree(peer_state_t *peer, uint32_t root_id) {
    if (root_id == PEER_NO_NODE) {
        return;
    }
    size_t top = 0u;
    free_stack[top] = root_id;
    top++;
    while (top > 0u) {
        top--;
        uint32_t current = free_stack[top];
        uint32_t child = peer->nodes[current].first_child;
        while (child != PEER_NO_NODE && top < PEER_MAX_NODES) {
            free_stack[top] = child;
            top++;
            child = peer->nodes[child].next_sibling;
        }
        peer->nodes[current].used = false;
    }
}

bool peer_tree_seg_digits(core_str_t seg) {
    if (seg.len == 0u) {
        return false;
    }
    for (size_t index = 0u; index < seg.len; index++) {
        unsigned char byte_val = (unsigned char)seg.ptr[index];
        if (byte_val < (unsigned char)'0' || byte_val > (unsigned char)'9') {
            return false;
        }
    }
    return true;
}

bool peer_tree_seg_index(core_str_t seg, size_t *out_index) {
    if (!peer_tree_seg_digits(seg) || seg.len > 9u || (seg.len > 1u && seg.ptr[0] == '0')) {
        return false;
    }
    uint64_t val = 0u;
    for (size_t index = 0u; index < seg.len; index++) {
        unsigned char digit = (unsigned char)seg.ptr[index];
        val = val * 10u + (uint64_t)(digit - (unsigned char)'0');
    }
    if (val > 4095u) {
        return false;
    }
    *out_index = (size_t)val;
    return true;
}

static bool seg_forbidden(core_str_t seg) {
    return core_str_eq(seg, core_str_from_cstr("__proto__")) ||
           core_str_eq(seg, core_str_from_cstr("constructor")) ||
           core_str_eq(seg, core_str_from_cstr("prototype"));
}

static bool decode_segment(core_str_t raw, tree_seg_t *out_seg) {
    size_t write_pos = 0u;
    for (size_t index = 0u; index < raw.len; index++) {
        char byte_val = raw.ptr[index];
        if (byte_val == '~') {
            if (index + 1u >= raw.len || (raw.ptr[index + 1u] != '0' && raw.ptr[index + 1u] != '1')) {
                return false;
            }
            index++;
            byte_val = (raw.ptr[index] == '1') ? '/' : '~';
        }
        if (write_pos >= PEER_STR_CAP) {
            return false;
        }
        out_seg->text[write_pos] = byte_val;
        write_pos++;
    }
    out_seg->len = write_pos;
    return !seg_forbidden((core_str_t){out_seg->text, out_seg->len});
}

static bool next_nonempty_seg(core_str_t path, size_t *pos, core_str_t *out_raw) {
    while (*pos < path.len && path.ptr[*pos] == '/') {
        (*pos)++;
    }
    size_t start = *pos;
    while (*pos < path.len && path.ptr[*pos] != '/') {
        (*pos)++;
    }
    *out_raw = (core_str_t){path.ptr + start, *pos - start};
    return out_raw->len > 0u;
}

bool peer_tree_parse_path(core_str_t path, tree_seg_t *out_segs, size_t *out_count) {
    size_t count = 0u;
    size_t pos = 0u;
    core_str_t raw;
    while (next_nonempty_seg(path, &pos, &raw)) {
        if (count >= TREE_MAX_SEGS || !decode_segment(raw, &out_segs[count])) {
            return false;
        }
        count++;
    }
    *out_count = count;
    return true;
}

void peer_tree_append_child(peer_state_t *peer, uint32_t parent_id, uint32_t child_id) {
    peer_node_t *parent = &peer->nodes[parent_id];
    peer->nodes[child_id].next_sibling = PEER_NO_NODE;
    if (parent->first_child == PEER_NO_NODE) {
        parent->first_child = child_id;
        return;
    }
    uint32_t cur = parent->first_child;
    while (peer->nodes[cur].next_sibling != PEER_NO_NODE) {
        cur = peer->nodes[cur].next_sibling;
    }
    peer->nodes[cur].next_sibling = child_id;
}

uint32_t peer_tree_find_obj(const peer_state_t *peer, uint32_t parent_id, core_str_t key, uint32_t *out_prev) {
    uint32_t prev = PEER_NO_NODE;
    uint32_t cur = peer->nodes[parent_id].first_child;
    while (cur != PEER_NO_NODE) {
        core_str_t cur_key = {peer->nodes[cur].key, peer->nodes[cur].key_len};
        if (core_str_eq(cur_key, key)) {
            if (out_prev != NULL) {
                *out_prev = prev;
            }
            return cur;
        }
        prev = cur;
        cur = peer->nodes[cur].next_sibling;
    }
    return PEER_NO_NODE;
}

arr_lookup_t peer_tree_find_arr(const peer_state_t *peer, uint32_t parent_id, size_t target_idx) {
    arr_lookup_t result = {PEER_NO_NODE, PEER_NO_NODE, 0u};
    uint32_t cur = peer->nodes[parent_id].first_child;
    while (cur != PEER_NO_NODE) {
        if (result.len == target_idx) {
            result.child_id = cur;
            return result;
        }
        result.prev_id = cur;
        cur = peer->nodes[cur].next_sibling;
        result.len++;
    }
    return result;
}

bool peer_tree_pad_array(peer_state_t *peer, uint32_t arr_id, size_t target_len) {
    size_t cur_len = 0u;
    uint32_t cur = peer->nodes[arr_id].first_child;
    while (cur != PEER_NO_NODE) {
        cur_len++;
        cur = peer->nodes[cur].next_sibling;
    }
    while (cur_len < target_len) {
        uint32_t null_id = peer_tree_alloc_node(peer, PEER_NULL);
        if (null_id == PEER_NO_NODE) {
            return false;
        }
        peer_tree_append_child(peer, arr_id, null_id);
        cur_len++;
    }
    return true;
}

void peer_tree_replace_link(peer_state_t *peer, tree_replace_t repl) {
    peer->nodes[repl.new_id].next_sibling = peer->nodes[repl.old_id].next_sibling;
    if (repl.prev_id == PEER_NO_NODE) {
        peer->nodes[repl.parent_id].first_child = repl.new_id;
    } else {
        peer->nodes[repl.prev_id].next_sibling = repl.new_id;
    }
    peer_tree_free_subtree(peer, repl.old_id);
}

static bool write_scalar_node(json_writer_t *writer, const jpull_tok_t *tok, peer_node_t *node) {
    if (tok->kind == JP_STRING) {
        node->kind = PEER_STRING;
        json_w_string(writer, tok->text);
    } else if (tok->kind == JP_NUMBER) {
        node->kind = PEER_NUMBER;
        json_w_number_text(writer, tok->text);
    } else if (tok->kind == JP_TRUE || tok->kind == JP_FALSE) {
        node->kind = PEER_BOOL;
        json_w_bool(writer, tok->kind == JP_TRUE);
    } else if (tok->kind == JP_NULL) {
        node->kind = PEER_NULL;
        json_w_null(writer);
    } else {
        return false;
    }
    return true;
}

static bool encode_scalar_text(const jpull_tok_t *tok, peer_node_t *node) {
    core_buf_t buf;
    json_writer_t writer;
    if (!core_buf_init(&buf, node->scalar, sizeof node->scalar) || !json_w_init(&writer, &buf)) {
        return false;
    }
    if (!write_scalar_node(&writer, tok, node)) {
        return false;
    }
    node->scalar_len = core_buf_len(&buf);
    return json_w_done(&writer);
}

static bool attach_obj_child(parse_ctx_t *ctx, uint32_t parent_id, uint32_t node_id) {
    if (!ctx->has_pending_key) {
        return false;
    }
    core_str_t key = {ctx->pending_key, ctx->pending_key_len};
    uint32_t prev_id = PEER_NO_NODE;
    uint32_t existing = peer_tree_find_obj(ctx->peer, parent_id, key, &prev_id);
    if (!peer_tree_copy_bytes(ctx->peer->nodes[node_id].key, &ctx->peer->nodes[node_id].key_len, PEER_STR_CAP, key)) {
        return false;
    }
    ctx->has_pending_key = false;
    if (existing != PEER_NO_NODE) {
        peer_tree_replace_link(ctx->peer, (tree_replace_t){parent_id, prev_id, existing, node_id});
        return true;
    }
    peer_tree_append_child(ctx->peer, parent_id, node_id);
    return true;
}

static bool attach_parsed_node(parse_ctx_t *ctx, uint32_t node_id) {
    if (ctx->depth == 0u) {
        ctx->root_id = node_id;
        return true;
    }
    uint32_t parent_id = ctx->stack[ctx->depth - 1u];
    if (ctx->peer->nodes[parent_id].kind == PEER_OBJECT) {
        return attach_obj_child(ctx, parent_id, node_id);
    }
    peer_tree_append_child(ctx->peer, parent_id, node_id);
    return true;
}

static bool parse_begin_container(parse_ctx_t *ctx, jpull_kind_t kind) {
    peer_node_kind_t node_kind = (kind == JP_BEGIN_OBJ) ? PEER_OBJECT : PEER_ARRAY;
    uint32_t node_id = peer_tree_alloc_node(ctx->peer, node_kind);
    if (node_id == PEER_NO_NODE || ctx->depth >= TREE_MAX_DEPTH || !attach_parsed_node(ctx, node_id)) {
        return false;
    }
    ctx->stack[ctx->depth] = node_id;
    ctx->depth++;
    return true;
}

static bool parse_step(parse_ctx_t *ctx, const jpull_tok_t *tok) {
    if (tok->kind == JP_KEY) {
        ctx->has_pending_key = true;
        return peer_tree_copy_bytes(ctx->pending_key, &ctx->pending_key_len, PEER_STR_CAP, tok->text);
    }
    if (tok->kind == JP_BEGIN_OBJ || tok->kind == JP_BEGIN_ARR) {
        return parse_begin_container(ctx, tok->kind);
    }
    if (tok->kind == JP_END_OBJ || tok->kind == JP_END_ARR) {
        if (ctx->depth == 0u) {
            return false;
        }
        ctx->depth--;
        return true;
    }
    uint32_t node_id = peer_tree_alloc_node(ctx->peer, PEER_NULL);
    return node_id != PEER_NO_NODE && encode_scalar_text(tok, &ctx->peer->nodes[node_id]) &&
           attach_parsed_node(ctx, node_id);
}

uint32_t peer_tree_parse_json(peer_state_t *peer, core_str_t json_val) {
    memset(&parse_ctx, 0, sizeof parse_ctx);
    parse_ctx.peer = peer;
    parse_ctx.root_id = PEER_NO_NODE;
    if (!jpull_init(&tree_pull, tree_pull_room, sizeof tree_pull_room, NULL) ||
        !jpull_feed(&tree_pull, json_val, true)) {
        return PEER_NO_NODE;
    }
    for (;;) {
        jpull_tok_t tok;
        jpull_kind_t kind = jpull_next(&tree_pull, &tok);
        if (kind == JP_END) {
            return (parse_ctx.depth == 0u) ? parse_ctx.root_id : PEER_NO_NODE;
        }
        if (kind == JP_ERROR || kind == JP_NEED_MORE || !parse_step(&parse_ctx, &tok)) {
            peer_tree_free_subtree(peer, parse_ctx.root_id);
            return PEER_NO_NODE;
        }
    }
}
