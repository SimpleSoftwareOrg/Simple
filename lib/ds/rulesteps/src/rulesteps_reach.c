#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/rulesteps/src/rulesteps_internal.h"

enum { STAMPS_OF_REACH = 2, HEADER_ENDING = sizeof ".h" - 1, HEADER_LEAST = HEADER_ENDING + 1 };

typedef struct rulesteps_reach_ctx {
    const buildgraph *graph;
    rulesteps_work *work;
    rulesteps_reach_stamps stamps;
    uint32_t start;
    uint32_t source;
} rulesteps_reach_ctx;

static void mark_target_headers(const rulesteps_reach_ctx *ctx, uint32_t node) {
    const buildgraph_target *row;
    if (node >= RULESTEPS_CTEST) return;
    row = &ctx->graph->targets[node];
    for (uint32_t offset = 0; offset < row->own_count; offset++) {
        const buildgraph_own *own = &ctx->graph->owns[row->first_own + offset];
        if (own->field == BUCKREAD_HEADERS) ctx->work->public_stamp[own->file] = ctx->stamps.seen;
    }
}

static bool is_seen_node(const rulesteps_reach_ctx *ctx, uint32_t node) {
    uint32_t mark = ctx->work->node_stamp[node];
    return mark == ctx->stamps.seen || mark == ctx->stamps.marked;
}

static core_str_t split_folder(core_str_t name, core_str_t *leaf) {
    for (size_t index = name.len; index > 0u; index--) {
        if (name.ptr[index - 1u] != '/') continue;
        *leaf = (core_str_t){name.ptr + index, name.len - index};
        return (core_str_t){name.ptr, index - 1u};
    }
    *leaf = name;
    return (core_str_t){0};
}

static void add_made(const rulesteps_reach_ctx *ctx, core_str_t name) {
    core_str_t leaf = {0};
    core_str_t folder = split_folder(name, &leaf);
    core_str_t stem;
    uint32_t target;
    if (leaf.len < HEADER_LEAST || leaf.ptr[leaf.len - HEADER_ENDING] != '.' || leaf.ptr[leaf.len - 1u] != 'h') return;
    stem = (core_str_t){leaf.ptr, leaf.len - HEADER_ENDING};
    target = buildgraph_target_at(ctx->graph, folder, stem);
    if (target == BUILDGRAPH_NONE || ctx->graph->targets[target].kind != BUCKREAD_EMBED) return;
    if (!is_seen_node(ctx, target) || ctx->work->node_stamp[target] == ctx->stamps.marked) return;
    ctx->work->node_stamp[target] = ctx->stamps.marked;
    ctx->work->made[ctx->work->made_count] = target;
    ctx->work->made_count++;
}

static void visit_include(const rulesteps_reach_ctx *ctx, const buildgraph_include *row) {
    if (row->file == BUILDGRAPH_NONE) {
        add_made(ctx, buildgraph_text(ctx->graph, row->name));
        return;
    }
    if (ctx->work->public_stamp[row->file] == ctx->stamps.seen) {
        if (ctx->work->file_stamp[row->file] == ctx->stamps.seen) return;
        ctx->work->file_stamp[row->file] = ctx->stamps.seen;
        ctx->work->files[ctx->work->file_count] = row->file;
        ctx->work->file_count++;
        return;
    }
    if (row->file == ctx->source || ctx->work->file_stamp[row->file] == ctx->stamps.marked) return;
    ctx->work->file_stamp[row->file] = ctx->stamps.marked;
    ctx->work->hidden[ctx->work->hidden_count] = row->file;
    ctx->work->hidden_count++;
}

static void add_all_public_for(const rulesteps_reach_ctx *ctx, uint32_t node) {
    const buildgraph_target *row;
    if (node >= RULESTEPS_CTEST) return;
    row = &ctx->graph->targets[node];
    for (uint32_t offset = 0; offset < row->own_count; offset++) {
        const buildgraph_own *own = &ctx->graph->owns[row->first_own + offset];
        if (own->field != BUCKREAD_HEADERS || ctx->work->file_stamp[own->file] == ctx->stamps.seen) continue;
        ctx->work->file_stamp[own->file] = ctx->stamps.seen;
        ctx->work->files[ctx->work->file_count] = own->file;
        ctx->work->file_count++;
    }
}

static void add_embed_if_needed(const rulesteps_reach_ctx *ctx, uint32_t node) {
    if (node >= RULESTEPS_CTEST || ctx->graph->targets[node].kind != BUCKREAD_EMBED) return;
    if (ctx->work->node_stamp[node] == ctx->stamps.marked) return;
    ctx->work->node_stamp[node] = ctx->stamps.marked;
    ctx->work->made[ctx->work->made_count] = node;
    ctx->work->made_count++;
}

static void add_all_seen(const rulesteps_reach_ctx *ctx) {
    add_all_public_for(ctx, ctx->start);
    for (uint32_t index = 0; index < ctx->work->node_count; index++) {
        add_all_public_for(ctx, ctx->work->nodes[index]);
    }
    add_embed_if_needed(ctx, ctx->start);
    for (uint32_t index = 0; index < ctx->work->node_count; index++) {
        add_embed_if_needed(ctx, ctx->work->nodes[index]);
    }
}

static void visit_line(const rulesteps_reach_ctx *ctx) {
    bool unsafe = false;
    uint32_t cursor = 0u;
    ctx->work->files[ctx->work->file_count] = ctx->source;
    ctx->work->file_count++;
    ctx->work->file_stamp[ctx->source] = ctx->stamps.seen;
    while (cursor < ctx->work->file_count) {
        const buildgraph_file *current = &ctx->graph->files[ctx->work->files[cursor]];
        cursor++;
        if (current->unsafe != 0u) unsafe = true;
        for (uint32_t offset = 0; offset < current->include_count; offset++) {
            visit_include(ctx, &ctx->graph->includes[current->first_include + offset]);
        }
    }
    if (unsafe) add_all_seen(ctx);
}

bool rulesteps_reach(const rulesteps *steps, uint32_t target, uint32_t file, rulesteps_work *work) {
    rulesteps_reach_ctx ctx = {steps->ask.graph, work, {0u, 0u}, target, file};
    work->file_count = 0u;
    work->made_count = 0u;
    work->hidden_count = 0u;
    if (target >= RULESTEPS_CTEST || file == BUILDGRAPH_NONE) return false;
    rulesteps_ensure_stamps(work, STAMPS_OF_REACH);
    rulesteps_walk(steps, target, true, work);
    ctx.stamps.seen = work->stamp;
    rulesteps_next_stamp(work);
    ctx.stamps.marked = work->stamp;
    mark_target_headers(&ctx, target);
    for (uint32_t index = 0; index < work->node_count; index++) {
        mark_target_headers(&ctx, work->nodes[index]);
    }
    visit_line(&ctx);
    return true;
}

uint32_t rulesteps_hidden(const rulesteps *steps, uint32_t step, rulesteps_work *work) {
    const rulesteps_step *row;
    if (steps == NULL || work == NULL || step >= steps->step_count) return 0u;
    row = &steps->steps[step];
    if (row->kind != RULESTEPS_COMPILE) return 0u;
    if (!rulesteps_reach(steps, row->target, row->file, work)) return 0u;
    return work->hidden_count;
}
