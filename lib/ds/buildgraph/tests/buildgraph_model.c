#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/buildgraph/tests/buildgraph_model.h"

void buildgraph_model_clear(buildgraph_model *model) {
    memset(model, 0, sizeof *model);
}

void buildgraph_model_drop(buildgraph_model *model, uint32_t slot) {
    model->packages[slot] = NULL;
    model->names[slot] = NULL;
    memset(model->wants[slot], 0, sizeof model->wants[slot]);
}

void buildgraph_model_put(buildgraph_model *model, uint32_t slot, const char *package, const char *name) {
    buildgraph_model_drop(model, slot);
    model->packages[slot] = package;
    model->names[slot] = name;
}

void buildgraph_model_use(buildgraph_model *model, uint32_t from, uint32_t onto) {
    model->wants[from][onto] = true;
}

static bool place_slot(buildgraph_model *model, const buildgraph *graph, uint32_t slot) {
    core_str_t package = core_str_from_cstr(model->packages[slot]);
    core_str_t name = core_str_from_cstr(model->names[slot]);
    uint32_t row = buildgraph_target_at(graph, package, name);
    const buildgraph_target *target;
    if (row >= graph->target_count || row >= BUILDGRAPH_MODEL_SLOTS) return false;
    target = &graph->targets[row];
    if (!core_str_eq(buildgraph_text(graph, target->name), name)) return false;
    if (!core_str_eq(buildgraph_text(graph, graph->packages[target->package].path), package)) return false;
    model->row_of[slot] = row;
    model->slot_of[row] = slot;
    model->count++;
    return true;
}

static void place_edges(buildgraph_model *model) {
    memset(model->edges, 0, sizeof model->edges);
    for (uint32_t from = 0; from < model->count; from++) {
        for (uint32_t onto = 0; onto < model->count; onto++) {
            model->edges[from][onto] = model->wants[model->slot_of[from]][model->slot_of[onto]];
        }
    }
}

static void close_edges(buildgraph_model *model) {
    uint32_t count = model->count;
    memcpy(model->reach, model->edges, sizeof model->reach);
    for (uint32_t middle = 0; middle < count; middle++) {
        for (uint32_t from = 0; from < count; from++) {
            if (!model->reach[from][middle]) continue;
            for (uint32_t onto = 0; onto < count; onto++) {
                model->reach[from][onto] = model->reach[from][onto] || model->reach[middle][onto];
            }
        }
    }
}

bool buildgraph_model_place(buildgraph_model *model, const buildgraph *graph) {
    model->count = 0u;
    for (uint32_t slot = 0; slot < BUILDGRAPH_MODEL_SLOTS; slot++) {
        if (model->names[slot] != NULL && !place_slot(model, graph, slot)) return false;
    }
    if (model->count != graph->target_count) return false;
    place_edges(model);
    close_edges(model);
    return true;
}

bool buildgraph_model_in_circle(const buildgraph_model *model) {
    for (uint32_t row = 0; row < model->count; row++) {
        if (model->reach[row][row]) return true;
    }
    return false;
}

static void start_with(buildgraph_set *set, uint32_t row) {
    buildgraph_start(set);
    buildgraph_add(set, row);
}

bool buildgraph_model_users_hold(const buildgraph_model *model, const buildgraph *graph, buildgraph_set *set) {
    for (uint32_t row = 0; row < model->count; row++) {
        start_with(set, row);
        buildgraph_add_users(graph, set);
        for (uint32_t other = 0; other < model->count; other++) {
            if (set->has[other] != (other == row || model->reach[other][row])) return false;
        }
    }
    return true;
}

bool buildgraph_model_needs_hold(const buildgraph_model *model, const buildgraph *graph, buildgraph_set *set) {
    for (uint32_t row = 0; row < model->count; row++) {
        start_with(set, row);
        buildgraph_add_needs(graph, set);
        for (uint32_t other = 0; other < model->count; other++) {
            if (set->has[other] != (other == row || model->reach[row][other])) return false;
        }
    }
    return true;
}

static bool same_package(const buildgraph_model *model, uint32_t left, uint32_t right) {
    return strcmp(model->packages[model->slot_of[left]], model->packages[model->slot_of[right]]) == 0;
}

static bool is_parent(const buildgraph_model *model, uint32_t row, uint32_t other) {
    if (same_package(model, row, other)) return other == row;
    for (uint32_t peer = 0; peer < model->count; peer++) {
        if (model->edges[peer][row] && same_package(model, peer, other)) return true;
    }
    return false;
}

bool buildgraph_model_parents_hold(const buildgraph_model *model, const buildgraph *graph, buildgraph_set *set) {
    for (uint32_t row = 0; row < model->count; row++) {
        start_with(set, row);
        buildgraph_add_parents(graph, set);
        for (uint32_t other = 0; other < model->count; other++) {
            if (set->has[other] != is_parent(model, row, other)) return false;
        }
    }
    return true;
}

bool buildgraph_model_marks_hold(const buildgraph_model *model, const buildgraph *graph) {
    for (uint32_t row = 0; row < model->count; row++) {
        bool marked = model->reach[row][row];
        for (uint32_t other = 0; other < model->count; other++) {
            if (model->reach[row][other] && model->reach[other][other]) marked = true;
        }
        if (((graph->targets[row].unsure & BUILDGRAPH_IN_CIRCLE) != 0u) != marked) return false;
    }
    return true;
}

bool buildgraph_model_circle_holds(const buildgraph_model *model, const buildgraph *graph) {
    uint32_t ring[BUILDGRAPH_MODEL_SLOTS];
    uint32_t length = buildgraph_circle(graph, ring, BUILDGRAPH_MODEL_SLOTS);
    if ((length > 0u) != buildgraph_model_in_circle(model) || length > BUILDGRAPH_MODEL_SLOTS || length > model->count) return false;
    for (uint32_t index = 0; index < length; index++) {
        uint32_t next = ring[(index + 1u) % length];
        if (ring[index] >= model->count || next >= model->count || !model->edges[ring[index]][next]) return false;
    }
    return true;
}
