#include <stdbool.h>
#include <stdint.h>

#include "tools/graphask/src/graphask_internal.h"

static void sift_entry(buildgraph_entry *entries, uint32_t start, uint32_t count) {
    uint32_t root = start;
    while (root < count / 2u) {
        uint32_t child = root * 2u + 1u;
        buildgraph_entry saved;
        if (child + 1u < count && graphask_compare_bytes(entries[child].path, entries[child + 1u].path) < 0) {
            child++;
        }
        if (graphask_compare_bytes(entries[root].path, entries[child].path) >= 0) return;
        saved = entries[root];
        entries[root] = entries[child];
        entries[child] = saved;
        root = child;
    }
}

void graphask_sort_entries(buildgraph_entry *entries, uint32_t count) {
    if (count < 2u) return;
    for (uint32_t index = count / 2u; index > 0u; index--) {
        sift_entry(entries, index - 1u, count);
    }
    for (uint32_t end = count; end > 1u; end--) {
        buildgraph_entry saved = entries[0];
        entries[0] = entries[end - 1u];
        entries[end - 1u] = saved;
        sift_entry(entries, 0u, end - 1u);
    }
}

static int compare_targets(graphask_state *state, uint32_t left_index, uint32_t right_index) {
    core_buf_t left;
    core_buf_t right;
    (void)core_buf_init(&left, state->left_buf, sizeof state->left_buf);
    (void)core_buf_init(&right, state->right_buf, sizeof state->right_buf);
    (void)graphask_format_target(&state->graph, left_index, &left);
    (void)graphask_format_target(&state->graph, right_index, &right);
    return graphask_compare_bytes(core_buf_str(&left), core_buf_str(&right));
}

static void sift_target(graphask_state *state, uint32_t start, uint32_t count) {
    uint32_t root = start;
    while (root < count / 2u) {
        uint32_t child = root * 2u + 1u;
        uint32_t saved;
        if (child + 1u < count && compare_targets(state, state->order[child], state->order[child + 1u]) < 0) {
            child++;
        }
        if (compare_targets(state, state->order[root], state->order[child]) >= 0) return;
        saved = state->order[root];
        state->order[root] = state->order[child];
        state->order[child] = saved;
        root = child;
    }
}

void graphask_sort_targets(graphask_state *state, uint32_t count) {
    if (count < 2u) return;
    for (uint32_t index = count / 2u; index > 0u; index--) {
        sift_target(state, index - 1u, count);
    }
    for (uint32_t end = count; end > 1u; end--) {
        uint32_t saved = state->order[0];
        state->order[0] = state->order[end - 1u];
        state->order[end - 1u] = saved;
        sift_target(state, 0u, end - 1u);
    }
}

static int compare_uses(graphask_state *state, uint32_t left_index, uint32_t right_index) {
    core_buf_t left;
    core_buf_t right;
    (void)core_buf_init(&left, state->left_buf, sizeof state->left_buf);
    (void)core_buf_init(&right, state->right_buf, sizeof state->right_buf);
    (void)graphask_format_use(&state->graph, left_index, &left);
    (void)graphask_format_use(&state->graph, right_index, &right);
    return graphask_compare_bytes(core_buf_str(&left), core_buf_str(&right));
}

static void sift_use(graphask_state *state, uint32_t start, uint32_t count) {
    uint32_t root = start;
    while (root < count / 2u) {
        uint32_t child = root * 2u + 1u;
        uint32_t saved;
        if (child + 1u < count && compare_uses(state, state->order[child], state->order[child + 1u]) < 0) {
            child++;
        }
        if (compare_uses(state, state->order[root], state->order[child]) >= 0) return;
        saved = state->order[root];
        state->order[root] = state->order[child];
        state->order[child] = saved;
        root = child;
    }
}

void graphask_sort_uses(graphask_state *state, uint32_t count) {
    if (count < 2u) return;
    for (uint32_t index = count / 2u; index > 0u; index--) {
        sift_use(state, index - 1u, count);
    }
    for (uint32_t end = count; end > 1u; end--) {
        uint32_t saved = state->order[0];
        state->order[0] = state->order[end - 1u];
        state->order[end - 1u] = saved;
        sift_use(state, 0u, end - 1u);
    }
}

static int compare_edges(graphask_state *state, graphask_edge left_edge, graphask_edge right_edge) {
    core_buf_t left;
    core_buf_t right;
    (void)core_buf_init(&left, state->left_buf, sizeof state->left_buf);
    (void)core_buf_init(&right, state->right_buf, sizeof state->right_buf);
    (void)graphask_format_edge(&state->graph, left_edge, &left);
    (void)graphask_format_edge(&state->graph, right_edge, &right);
    return graphask_compare_bytes(core_buf_str(&left), core_buf_str(&right));
}

static void sift_edge(graphask_state *state, uint32_t start, uint32_t count) {
    uint32_t root = start;
    while (root < count / 2u) {
        uint32_t child = root * 2u + 1u;
        graphask_edge saved;
        if (child + 1u < count && compare_edges(state, state->edges[child], state->edges[child + 1u]) < 0) {
            child++;
        }
        if (compare_edges(state, state->edges[root], state->edges[child]) >= 0) return;
        saved = state->edges[root];
        state->edges[root] = state->edges[child];
        state->edges[child] = saved;
        root = child;
    }
}

void graphask_sort_edges(graphask_state *state, uint32_t count) {
    if (count < 2u) return;
    for (uint32_t index = count / 2u; index > 0u; index--) {
        sift_edge(state, index - 1u, count);
    }
    for (uint32_t end = count; end > 1u; end--) {
        graphask_edge saved = state->edges[0];
        state->edges[0] = state->edges[end - 1u];
        state->edges[end - 1u] = saved;
        sift_edge(state, 0u, end - 1u);
    }
}
