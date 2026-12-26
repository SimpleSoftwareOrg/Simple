#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/rulesteps/src/rulesteps_internal.h"

typedef struct rulesteps_walk_state {
    const rulesteps *steps;
    rulesteps_work *work;
    uint32_t depth;
} rulesteps_walk_state;

void rulesteps_ensure_stamps(rulesteps_work *work, uint32_t needed) {
    if (work->stamp > UINT32_MAX - needed) {
        memset(work->node_stamp, 0, sizeof work->node_stamp);
        memset(work->file_stamp, 0, sizeof work->file_stamp);
        memset(work->public_stamp, 0, sizeof work->public_stamp);
        work->stamp = 0u;
    }
}

void rulesteps_next_stamp(rulesteps_work *work) {
    rulesteps_ensure_stamps(work, 1u);
    work->stamp++;
}

static void push_node(rulesteps_walk_state *state, uint32_t node) {
    if (node == BUILDGRAPH_NONE || state->work->node_stamp[node] == state->work->stamp) return;
    state->work->node_stamp[node] = state->work->stamp;
    state->work->stack[state->depth] = node;
    state->depth++;
}

static void push_uses(rulesteps_walk_state *state, const buildgraph_target *row, bool exported) {
    const buildgraph *graph = state->steps->ask.graph;
    uint32_t want = exported ? 1u : 0u;
    for (uint32_t offset = row->use_count; offset > 0u; offset--) {
        const buildgraph_use *use = &graph->uses[row->first_use + offset - 1u];
        uint32_t next;
        if ((use->exported != 0u ? 1u : 0u) != want) continue;
        next = use->cell != 0u ? rulesteps_outside_of(graph, use) : use->target;
        push_node(state, next);
    }
}

static void push_children(rulesteps_walk_state *state, uint32_t node, bool only_exported) {
    const buildgraph_target *row;
    if (node >= RULESTEPS_CTEST) return;
    row = &state->steps->ask.graph->targets[node];
    push_uses(state, row, true);
    if (only_exported) return;
    if (row->kind == BUCKREAD_TEST) push_node(state, RULESTEPS_CTEST);
    push_uses(state, row, false);
}

void rulesteps_walk(const rulesteps *steps, uint32_t start, bool only_exported, rulesteps_work *work) {
    rulesteps_walk_state state = {steps, work, 0u};
    rulesteps_next_stamp(work);
    work->node_count = 0u;
    work->node_stamp[start] = work->stamp;
    push_children(&state, start, false);
    while (state.depth != 0u) {
        uint32_t node;
        state.depth--;
        node = work->stack[state.depth];
        work->nodes[work->node_count] = node;
        work->node_count++;
        push_children(&state, node, only_exported);
    }
}

bool rulesteps_nodes_have(const rulesteps_work *work, uint32_t wanted) {
    for (uint32_t index = 0; index < work->node_count; index++) {
        if (work->nodes[index] == wanted) return true;
    }
    return false;
}
