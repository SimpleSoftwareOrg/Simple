#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/rulesteps/src/rulesteps_internal.h"

static bool target_in_mode(uint32_t kind, buildgraph_mode mode) {
    if (kind == BUCKREAD_LIBRARY || kind == BUCKREAD_EMBED) return true;
    return (kind == BUCKREAD_FUZZ) == (mode == BUILDGRAPH_FUZZ);
}

static bool valid_ask(const rulesteps_ask *ask) {
    if (ask == NULL || ask->graph == NULL || ask->set == NULL || ask->runs == 0u) return false;
    if (ask->graph->target_count > BUILDGRAPH_TARGETS || ask->graph->file_count > BUILDGRAPH_FILES) return false;
    return ask->mode == BUILDGRAPH_RELEASE || ask->mode == BUILDGRAPH_SANITIZER || ask->mode == BUILDGRAPH_FUZZ;
}

static bool set_is_closed(const buildgraph *graph, const buildgraph_set *set) {
    for (uint32_t target = 0; target < graph->target_count; target++) {
        const buildgraph_target *row = &graph->targets[target];
        if (!set->has[target]) continue;
        for (uint32_t offset = 0; offset < row->use_count; offset++) {
            const buildgraph_use *use = &graph->uses[row->first_use + offset];
            if (use->cell != 0u || use->target == BUILDGRAPH_NONE) continue;
            if (!set->has[use->target]) return false;
        }
    }
    return true;
}

static bool add_step(rulesteps *steps, uint32_t kind, uint32_t target, uint32_t file) {
    rulesteps_step *row;
    if (steps->step_count >= RULESTEPS_STEPS) return false;
    if (steps->first[target] == BUILDGRAPH_NONE) steps->first[target] = steps->step_count;
    row = &steps->steps[steps->step_count];
    steps->step_count++;
    row->kind = kind;
    row->target = target;
    row->file = file;
    row->first_before = 0u;
    row->before_count = 0u;
    return true;
}

static bool add_before(rulesteps *steps, uint32_t before) {
    if (steps->before_count >= RULESTEPS_BEFORES) return false;
    steps->befores[steps->before_count] = before;
    steps->before_count++;
    return true;
}

static bool has_live_test(const rulesteps *steps) {
    const buildgraph *graph = steps->ask.graph;
    if (steps->ask.mode == BUILDGRAPH_FUZZ) return false;
    for (uint32_t target = 0; target < graph->target_count; target++) {
        if (!steps->ask.set->has[target] || steps->why[target].reason != RULESTEPS_FINE) continue;
        if (graph->targets[target].kind == BUCKREAD_TEST) return true;
    }
    return false;
}

static uint32_t final_step_kind(uint32_t kind) {
    if (kind == BUCKREAD_LIBRARY) return RULESTEPS_PACK;
    if (kind == BUCKREAD_TEST) return RULESTEPS_TEST;
    if (kind == BUCKREAD_FUZZ) return RULESTEPS_FUZZ;
    return RULESTEPS_LINK;
}

static bool add_embed_steps(rulesteps *steps, uint32_t target) {
    bool holds = add_step(steps, RULESTEPS_MAKE, target, BUILDGRAPH_NONE) &&
                 add_step(steps, RULESTEPS_COMPILE, target, BUILDGRAPH_NONE) &&
                 add_step(steps, RULESTEPS_PACK, target, BUILDGRAPH_NONE);
    if (holds) steps->last[target] = steps->step_count - 1u;
    return holds;
}

static bool add_target_steps(rulesteps *steps, uint32_t target) {
    const buildgraph *graph = steps->ask.graph;
    const buildgraph_target *row = &graph->targets[target];
    uint32_t sources = 0u;
    if (row->kind == BUCKREAD_EMBED) return add_embed_steps(steps, target);
    for (uint32_t offset = 0; offset < row->own_count; offset++) {
        const buildgraph_own *own = &graph->owns[row->first_own + offset];
        if (own->field != BUCKREAD_SRCS) continue;
        if (!add_step(steps, RULESTEPS_COMPILE, target, own->file)) return false;
        sources++;
    }
    if (row->kind == BUCKREAD_LIBRARY && sources == 0u) return true;
    if (!add_step(steps, final_step_kind(row->kind), target, BUILDGRAPH_NONE)) return false;
    steps->last[target] = steps->step_count - 1u;
    return true;
}

static bool add_all_steps(rulesteps *steps) {
    const buildgraph *graph = steps->ask.graph;
    if (has_live_test(steps)) {
        if (!add_step(steps, RULESTEPS_COMPILE, RULESTEPS_CTEST, 0u)) return false;
        if (!add_step(steps, RULESTEPS_COMPILE, RULESTEPS_CTEST, 1u)) return false;
        if (!add_step(steps, RULESTEPS_PACK, RULESTEPS_CTEST, BUILDGRAPH_NONE)) return false;
        steps->last[RULESTEPS_CTEST] = steps->step_count - 1u;
    }
    for (uint32_t target = 0; target < graph->target_count; target++) {
        if (!steps->ask.set->has[target] || steps->why[target].reason != RULESTEPS_FINE) continue;
        if (!target_in_mode(graph->targets[target].kind, steps->ask.mode)) continue;
        if (!add_target_steps(steps, target)) return false;
    }
    return true;
}

uint32_t rulesteps_first_object_step(const rulesteps *steps, uint32_t node) {
    uint32_t first = steps->first[node];
    if (node < RULESTEPS_CTEST && steps->ask.graph->targets[node].kind == BUCKREAD_EMBED) {
        return first + 1u;
    }
    return first;
}

static bool add_compile_befores(rulesteps *steps, uint32_t index, rulesteps_work *work) {
    const rulesteps_step *row = &steps->steps[index];
    if (row->target == RULESTEPS_CTEST) return true;
    if (row->file == BUILDGRAPH_NONE) return add_before(steps, index - 1u);
    if (!rulesteps_reach(steps, row->target, row->file, work)) return false;
    for (uint32_t offset = 0; offset < work->made_count; offset++) {
        if (!add_before(steps, steps->first[work->made[offset]])) return false;
    }
    return true;
}

static bool add_link_befores(rulesteps *steps, uint32_t index, rulesteps_work *work) {
    const rulesteps_step *row = &steps->steps[index];
    uint32_t first = rulesteps_first_object_step(steps, row->target);
    for (uint32_t own = first; own < index; own++) {
        if (!add_before(steps, own)) return false;
    }
    if (row->kind == RULESTEPS_PACK) return true;
    rulesteps_walk(steps, row->target, false, work);
    for (uint32_t offset = 0; offset < work->node_count; offset++) {
        uint32_t node = work->nodes[offset];
        if (node == RULESTEPS_MBEDTLS || steps->last[node] == BUILDGRAPH_NONE) continue;
        if (!add_before(steps, steps->last[node])) return false;
    }
    return true;
}

static bool add_all_befores(rulesteps *steps, rulesteps_work *work) {
    for (uint32_t index = 0; index < steps->step_count; index++) {
        uint32_t start = steps->before_count;
        uint32_t kind = steps->steps[index].kind;
        bool holds = true;
        if (kind == RULESTEPS_COMPILE) holds = add_compile_befores(steps, index, work);
        else if (kind != RULESTEPS_MAKE) holds = add_link_befores(steps, index, work);
        if (!holds) return false;
        steps->steps[index].first_before = start;
        steps->steps[index].before_count = steps->before_count - start;
    }
    return true;
}

static void reset_tables(rulesteps *steps, const rulesteps_ask *ask, rulesteps_work *work) {
    steps->ask = *ask;
    steps->step_count = 0u;
    steps->before_count = 0u;
    memset(steps->why, 0, ask->graph->target_count * sizeof steps->why[0]);
    for (uint32_t node = 0; node < ask->graph->target_count; node++) {
        steps->first[node] = BUILDGRAPH_NONE;
        steps->last[node] = BUILDGRAPH_NONE;
    }
    steps->first[RULESTEPS_CTEST] = BUILDGRAPH_NONE;
    steps->last[RULESTEPS_CTEST] = BUILDGRAPH_NONE;
    steps->first[RULESTEPS_MBEDTLS] = BUILDGRAPH_NONE;
    steps->last[RULESTEPS_MBEDTLS] = BUILDGRAPH_NONE;
    memset(work, 0, sizeof *work);
}

rulesteps_code rulesteps_make(rulesteps *steps, const rulesteps_ask *ask, rulesteps_work *work) {
    if (steps == NULL || work == NULL || !valid_ask(ask)) return RULESTEPS_BAD_ASK;
    if (!set_is_closed(ask->graph, ask->set)) return RULESTEPS_NOT_CLOSED;
    reset_tables(steps, ask, work);
    rulesteps_why_all(steps);
    if (!add_all_steps(steps) || !add_all_befores(steps, work)) {
        steps->step_count = 0u;
        steps->before_count = 0u;
        return RULESTEPS_FULL;
    }
    return RULESTEPS_MADE;
}
