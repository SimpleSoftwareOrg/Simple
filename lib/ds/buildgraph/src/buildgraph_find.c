#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/buildgraph/src/buildgraph_internal.h"

enum { SEARCH_HALVES = 2 };

static bool range_ok(uint32_t first, uint32_t count, uint32_t total) {
    return first <= total && count <= total - first;
}

static bool core_counts_ok(const buildgraph *graph) {
    if (graph == NULL || graph->form != BUILDGRAPH_FORM) return false;
    if (graph->package_count > BUILDGRAPH_PACKAGES || graph->target_count > BUILDGRAPH_TARGETS) return false;
    return graph->file_count <= BUILDGRAPH_FILES && graph->part_count <= BUILDGRAPH_PARTS;
}

static bool rest_counts_ok(const buildgraph *graph) {
    if (graph->use_count > BUILDGRAPH_USES || graph->user_count > BUILDGRAPH_USES) return false;
    if (graph->setting_count > BUILDGRAPH_SETTINGS || graph->own_count > BUILDGRAPH_OWNS) return false;
    return graph->include_count <= BUILDGRAPH_INCLUDES && graph->text_bytes >= BUILDGRAPH_LENGTH_BYTES &&
           graph->text_bytes <= BUILDGRAPH_TEXT_BYTES;
}

static bool counts_ok(const buildgraph *graph) {
    return core_counts_ok(graph) && rest_counts_ok(graph);
}

static bool target_ok(const buildgraph *graph, const buildgraph_target *target) {
    if (!buildgraph_text_ok(graph, target->name) || target->package >= graph->package_count) return false;
    if (!range_ok(target->first_part, target->part_count, graph->part_count)) return false;
    if (!range_ok(target->first_use, target->use_count, graph->use_count)) return false;
    if (!range_ok(target->first_setting, target->setting_count, graph->setting_count)) return false;
    if (!range_ok(target->first_own, target->own_count, graph->own_count)) return false;
    return range_ok(target->first_user, target->user_count, graph->user_count);
}

static bool packages_ok(const buildgraph *graph) {
    for (uint32_t index = 0; index < graph->package_count; index++) {
        const buildgraph_package *row = &graph->packages[index];
        if (!buildgraph_text_ok(graph, row->path)) return false;
        if (!range_ok(row->first_target, row->target_count, graph->target_count)) return false;
    }
    return true;
}

static bool files_ok(const buildgraph *graph) {
    for (uint32_t index = 0; index < graph->file_count; index++) {
        const buildgraph_file *row = &graph->files[index];
        if (!buildgraph_text_ok(graph, row->path)) return false;
        if (!range_ok(row->first_include, row->include_count, graph->include_count)) return false;
        if (row->package != BUILDGRAPH_NONE && row->package >= graph->package_count) return false;
    }
    return true;
}

static bool rows_ok(const buildgraph *graph) {
    if (!packages_ok(graph) || !files_ok(graph)) return false;
    for (uint32_t index = 0; index < graph->target_count; index++) {
        if (!target_ok(graph, &graph->targets[index])) return false;
    }
    return true;
}

static bool uses_ok(const buildgraph *graph) {
    for (uint32_t index = 0; index < graph->use_count; index++) {
        const buildgraph_use *row = &graph->uses[index];
        if (!buildgraph_text_ok(graph, row->cell) || !buildgraph_text_ok(graph, row->package)) return false;
        if (!buildgraph_text_ok(graph, row->name)) return false;
        if (row->target != BUILDGRAPH_NONE && row->target >= graph->target_count) return false;
    }
    return true;
}

static bool leaf_rows_ok(const buildgraph *graph) {
    for (uint32_t index = 0; index < graph->part_count; index++) {
        if (!buildgraph_text_ok(graph, graph->parts[index].text)) return false;
    }
    if (!uses_ok(graph)) return false;
    for (uint32_t index = 0; index < graph->user_count; index++) {
        if (graph->users[index] >= graph->target_count) return false;
    }
    return true;
}

static bool extra_rows_ok(const buildgraph *graph) {
    for (uint32_t index = 0; index < graph->setting_count; index++) {
        const buildgraph_setting *row = &graph->settings[index];
        if (!buildgraph_text_ok(graph, row->name) || !buildgraph_text_ok(graph, row->text)) return false;
    }
    for (uint32_t index = 0; index < graph->own_count; index++) {
        if (graph->owns[index].file >= graph->file_count) return false;
    }
    for (uint32_t index = 0; index < graph->include_count; index++) {
        const buildgraph_include *row = &graph->includes[index];
        if (!buildgraph_text_ok(graph, row->name)) return false;
        if (row->file != BUILDGRAPH_NONE && row->file >= graph->file_count) return false;
    }
    return true;
}

bool buildgraph_sound(const buildgraph *graph) {
    return counts_ok(graph) && rows_ok(graph) && leaf_rows_ok(graph) && extra_rows_ok(graph);
}

uint32_t buildgraph_file_at(const buildgraph *graph, core_str_t path) {
    uint32_t low = 0;
    uint32_t high = graph->file_count;
    while (low < high) {
        uint32_t middle = low + (high - low) / SEARCH_HALVES;
        int order = buildgraph_compare(buildgraph_text(graph, graph->files[middle].path), path);
        if (order == 0) return middle;
        if (order < 0) low = middle + 1u;
        else high = middle;
    }
    return BUILDGRAPH_NONE;
}

uint32_t buildgraph_package_at(const buildgraph *graph, core_str_t path) {
    uint32_t low = 0;
    uint32_t high = graph->package_count;
    while (low < high) {
        uint32_t middle = low + (high - low) / SEARCH_HALVES;
        int order = buildgraph_label_order(buildgraph_text(graph, graph->packages[middle].path), path);
        if (order == 0) return middle;
        if (order < 0) low = middle + 1u;
        else high = middle;
    }
    return BUILDGRAPH_NONE;
}

uint32_t buildgraph_package_of(const buildgraph *graph, core_str_t path) {
    core_str_t folder = path;
    while (folder.len > 0) {
        uint32_t found;
        folder = buildgraph_folder_of(folder);
        found = buildgraph_package_at(graph, folder);
        if (found != BUILDGRAPH_NONE) return found;
    }
    return buildgraph_package_at(graph, (core_str_t){0});
}

uint32_t buildgraph_target_at(const buildgraph *graph, core_str_t package, core_str_t name) {
    uint32_t package_index = buildgraph_package_at(graph, package);
    const buildgraph_package *row;
    uint32_t low = 0;
    uint32_t high;
    if (package_index == BUILDGRAPH_NONE) return BUILDGRAPH_NONE;
    row = &graph->packages[package_index];
    high = row->target_count;
    while (low < high) {
        uint32_t middle = low + (high - low) / SEARCH_HALVES;
        int order = buildgraph_compare(buildgraph_text(graph, graph->targets[row->first_target + middle].name), name);
        if (order == 0) return row->first_target + middle;
        if (order < 0) low = middle + 1u;
        else high = middle;
    }
    return BUILDGRAPH_NONE;
}
