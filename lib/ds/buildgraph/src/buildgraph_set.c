#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/buildgraph/src/buildgraph_internal.h"

void buildgraph_start(buildgraph_set *set) {
    memset(set, 0, sizeof *set);
}

void buildgraph_add(buildgraph_set *set, uint32_t target) {
    if (target >= BUILDGRAPH_TARGETS || set->has[target]) return;
    set->has[target] = true;
    set->line[set->count] = target;
    set->count++;
}

void buildgraph_add_package(const buildgraph *graph, uint32_t package, buildgraph_set *set) {
    const buildgraph_package *row;
    if (package >= graph->package_count) return;
    row = &graph->packages[package];
    for (uint32_t offset = 0; offset < row->target_count; offset++) {
        buildgraph_add(set, row->first_target + offset);
    }
}

void buildgraph_add_parents(const buildgraph *graph, buildgraph_set *set) {
    uint32_t count = set->count;
    for (uint32_t index = 0; index < count; index++) {
        const buildgraph_target *member = &graph->targets[set->line[index]];
        for (uint32_t offset = 0; offset < member->user_count; offset++) {
            uint32_t user = graph->users[member->first_user + offset];
            uint32_t package = graph->targets[user].package;
            if (package != member->package) buildgraph_add_package(graph, package, set);
        }
    }
}

void buildgraph_add_users(const buildgraph *graph, buildgraph_set *set) {
    for (uint32_t index = 0; index < set->count; index++) {
        const buildgraph_target *member = &graph->targets[set->line[index]];
        for (uint32_t offset = 0; offset < member->user_count; offset++) {
            buildgraph_add(set, graph->users[member->first_user + offset]);
        }
    }
}

void buildgraph_add_needs(const buildgraph *graph, buildgraph_set *set) {
    for (uint32_t index = 0; index < set->count; index++) {
        const buildgraph_target *member = &graph->targets[set->line[index]];
        for (uint32_t offset = 0; offset < member->use_count; offset++) {
            uint32_t onto = graph->uses[member->first_use + offset].target;
            if (onto != BUILDGRAPH_NONE) buildgraph_add(set, onto);
        }
    }
}

static bool includes_marked(const buildgraph *graph, const buildgraph_set *set, const buildgraph_file *file) {
    for (uint32_t offset = 0; offset < file->include_count; offset++) {
        uint32_t next = graph->includes[file->first_include + offset].file;
        if (next != BUILDGRAPH_NONE && set->files[next]) return true;
    }
    return false;
}

static bool owns_marked(const buildgraph *graph, const buildgraph_set *set, const buildgraph_target *target) {
    for (uint32_t offset = 0; offset < target->own_count; offset++) {
        if (set->files[graph->owns[target->first_own + offset].file]) return true;
    }
    return false;
}

static void mark_includers(const buildgraph *graph, buildgraph_set *set, uint32_t file_index) {
    bool more = true;
    memset(set->files, 0, sizeof set->files);
    set->files[file_index] = true;
    while (more) {
        more = false;
        for (uint32_t index = 0; index < graph->file_count; index++) {
            if (set->files[index] || !includes_marked(graph, set, &graph->files[index])) continue;
            set->files[index] = true;
            more = true;
        }
    }
}

bool buildgraph_add_touched(const buildgraph *graph, core_str_t path, buildgraph_set *set) {
    uint32_t file_index = buildgraph_file_at(graph, path);
    uint32_t package_index = buildgraph_package_of(graph, path);
    if (file_index == BUILDGRAPH_NONE || buildgraph_is_buck(path)) {
        if (package_index == BUILDGRAPH_NONE) return false;
        buildgraph_add_package(graph, package_index, set);
        return true;
    }
    mark_includers(graph, set, file_index);
    for (uint32_t index = 0; index < graph->target_count; index++) {
        if (owns_marked(graph, set, &graph->targets[index])) buildgraph_add(set, index);
    }
    return true;
}
