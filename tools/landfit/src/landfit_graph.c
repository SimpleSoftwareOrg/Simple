#include <string.h>

#include "tools/landfit/landfit.h"

void landfit_graph_reset(landfit_graph *graph) {
    memset(graph, 0, sizeof *graph);
    graph->complete = true;
}

int32_t landfit_graph_find_package(const landfit_graph *graph, core_str_t package) {
    for (uint32_t index = 0u; index < graph->package_count; index++) {
        if (core_str_eq(graph->packages[index], package)) {
            return (int32_t)index;
        }
    }
    return -1;
}

int32_t landfit_graph_add_package(landfit_graph *graph, core_str_t package) {
    int32_t existing = landfit_graph_find_package(graph, package);
    if (existing >= 0) {
        return existing;
    }
    size_t room = sizeof graph->store - graph->store_used;
    if (graph->package_count >= LANDFIT_PACKAGES || package.len > room) {
        graph->complete = false;
        return -1;
    }
    if (package.len > 0u) {
        memcpy(graph->store + graph->store_used, package.ptr, package.len);
    }
    graph->packages[graph->package_count] = (core_str_t){graph->store + graph->store_used, package.len};
    graph->store_used += package.len;
    graph->package_count += 1u;
    return (int32_t)(graph->package_count - 1u);
}

static bool has_edge(const landfit_graph *graph, uint16_t from, uint16_t into) {
    uint32_t index = graph->edge_count;
    while (index > 0u && graph->edges[index - 1u].from == from) {
        index -= 1u;
        if (graph->edges[index].into == into) return true;
    }
    return false;
}

static void add_edge(landfit_graph *graph, uint16_t from, uint16_t into) {
    if (from == into || has_edge(graph, from, into)) {
        return;
    }
    if (graph->edge_count >= LANDFIT_EDGES) {
        graph->complete = false;
        return;
    }
    graph->edges[graph->edge_count].from = from;
    graph->edges[graph->edge_count].into = into;
    graph->edge_count += 1u;
}

static void scan_argument(landfit_graph *graph, const buckread_memory *memory, uint16_t from,
                          const buckread_argument *argument) {
    for (uint32_t offset = 0u; offset < argument->item_count; offset++) {
        const buckread_item *item = &memory->items[argument->first_item + offset];
        if (item->sort != BUCKREAD_LABEL || item->cell.len != 0u) {
            continue;
        }
        core_str_t target_package = item->package.len == 0u ? core_str_from_cstr(".") : item->package;
        int32_t target_index = landfit_graph_add_package(graph, target_package);
        if (target_index >= 0) {
            add_edge(graph, from, (uint16_t)target_index);
        }
    }
}

static void scan_target(landfit_graph *graph, const buckread_memory *memory, uint16_t from,
                        const buckread_target *target) {
    const buckread_argument *deps = buckread_find(memory, target, BUCKREAD_DEPS);
    const buckread_argument *exported = buckread_find(memory, target, BUCKREAD_EXPORTED_DEPS);
    if (deps != NULL) {
        scan_argument(graph, memory, from, deps);
    }
    if (exported != NULL) {
        scan_argument(graph, memory, from, exported);
    }
}

static core_str_t normalize_package(core_str_t package) {
    if (package.len == 0u) {
        return core_str_from_cstr(".");
    }
    return package;
}

bool landfit_graph_add_buck(landfit_graph *graph, core_str_t package, core_str_t text) {
    core_str_t buck_package = core_str_eq(package, core_str_from_cstr(".")) ? (core_str_t){"", 0u} : package;
    buckread_memory memory = {
        graph->targets, graph->arguments, graph->items, graph->names,
        LANDFIT_BUCK_TARGETS, LANDFIT_BUCK_ARGS, LANDFIT_BUCK_ITEMS, LANDFIT_BUCK_NAMES,
    };
    buckread_answer answer = buckread_read(text, buck_package, &memory);
    if (answer.code != BUCKREAD_READ) {
        graph->complete = false;
        return false;
    }
    int32_t from = landfit_graph_add_package(graph, normalize_package(package));
    if (from < 0) return false;
    for (uint32_t index = 0u; index < answer.targets; index++) {
        scan_target(graph, &memory, (uint16_t)from, &graph->targets[index]);
    }
    return graph->complete;
}

static bool seed_targets(const landfit_graph *graph, const landfit_folder_set *targets, bool *marked) {
    bool any = false;
    for (uint32_t index = 0u; index < targets->count; index++) {
        int32_t slot = landfit_graph_find_package(graph, targets->items[index]);
        if (slot >= 0) {
            marked[slot] = true;
            any = true;
        }
    }
    return any;
}

bool landfit_graph_mark_users(const landfit_graph *graph, const landfit_folder_set *targets, bool *marked) {
    memset(marked, 0, graph->package_count * sizeof *marked);
    if (!seed_targets(graph, targets, marked)) {
        return graph->complete;
    }
    bool changed = true;
    while (changed) {
        changed = false;
        for (uint32_t index = 0u; index < graph->edge_count; index++) {
            uint16_t from = graph->edges[index].from;
            uint16_t into = graph->edges[index].into;
            if (marked[into] && !marked[from]) {
                marked[from] = true;
                changed = true;
            }
        }
    }
    return graph->complete;
}

uint32_t landfit_graph_classify(const landfit_graph *graph, const landfit_folder_set *undone,
                                const landfit_folder_set *changed, const bool *marked) {
    bool uses = false;
    for (uint32_t index = 0u; index < changed->count; index++) {
        core_str_t folder = changed->items[index];
        if (landfit_folder_has(undone, folder)) {
            return LANDORDER_BUILT_ON_SAME_FOLDERS;
        }
        int32_t slot = landfit_graph_find_package(graph, folder);
        if (slot >= 0 && marked[slot]) {
            uses = true;
        }
    }
    if (uses) {
        return LANDORDER_BUILT_ON_FOLDERS_THAT_USE_THEM;
    }
    return graph->complete ? LANDORDER_BUILT_ON_NOTHING : LANDORDER_BUILT_ON_NOT_KNOWN;
}
