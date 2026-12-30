#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/buildgraph/src/buildgraph_internal.h"

enum { SEARCH_HALVES = 2 };

static bool port_has(void *context, core_str_t path) {
    return buildgraph_file_at(context, path) != BUILDGRAPH_NONE;
}

static void link_file_includes(buildgraph *graph, const includes_port *port, uint32_t file_index) {
    buildgraph_file *file = &graph->files[file_index];
    core_str_t folder = buildgraph_folder_of(buildgraph_text(graph, file->path));
    for (uint32_t offset = 0; offset < file->include_count; offset++) {
        buildgraph_include *row = &graph->includes[file->first_include + offset];
        includes_kind kind = row->kind == INCLUDES_QUOTED ? INCLUDES_QUOTED : INCLUDES_ANGLED;
        includes_row asked = {buildgraph_text(graph, row->name), 0u, kind};
        includes_path found;
        row->file = includes_find(port, folder, &asked, &found)
                        ? buildgraph_file_at(graph, (core_str_t){found.bytes, found.length})
                        : BUILDGRAPH_NONE;
    }
}

static bool add_own(buildgraph_maker *maker, uint32_t target_index, uint32_t file_index, uint32_t field) {
    buildgraph *graph = maker->graph;
    if (maker->work->owner[file_index] == target_index + 1u) return true;
    if (graph->own_count >= BUILDGRAPH_OWNS) return buildgraph_refuse(maker, BUILDGRAPH_FULL, (core_str_t){0});
    maker->work->owner[file_index] = target_index + 1u;
    graph->owns[graph->own_count].file = file_index;
    graph->owns[graph->own_count].field = field;
    graph->own_count++;
    graph->targets[target_index].own_count++;
    return true;
}

static bool excluded_by_glob(const buildgraph *graph, const buildgraph_target *target, uint32_t glob, core_str_t rest) {
    for (uint32_t offset = 0; offset < target->part_count; offset++) {
        const buildgraph_part *other = &graph->parts[target->first_part + offset];
        if (other->sort == BUCKREAD_LEFT_OUT && other->glob == glob) {
            if (buildgraph_fits(buildgraph_text(graph, other->text), rest)) return true;
        }
    }
    return false;
}

static uint32_t find_prefix(const buildgraph *graph, core_str_t prefix) {
    uint32_t low = 0;
    uint32_t high = graph->file_count;
    while (low < high) {
        uint32_t middle = low + (high - low) / SEARCH_HALVES;
        if (buildgraph_compare(buildgraph_text(graph, graph->files[middle].path), prefix) == BUILDGRAPH_BEFORE) low = middle + 1u;
        else high = middle;
    }
    return low;
}

static bool link_pattern_in(buildgraph_maker *maker, uint32_t target_index, const buildgraph_part *part,
                            core_str_t prefix) {
    buildgraph *graph = maker->graph;
    buildgraph_target *target = &graph->targets[target_index];
    core_str_t pattern = buildgraph_text(graph, part->text);
    for (uint32_t file_index = find_prefix(graph, prefix); file_index < graph->file_count; file_index++) {
        core_str_t path = buildgraph_text(graph, graph->files[file_index].path);
        core_str_t rest;
        if (!core_str_starts_with(path, prefix)) break;
        if (graph->files[file_index].package != target->package) continue;
        rest = (core_str_t){path.ptr + prefix.len, path.len - prefix.len};
        if (buildgraph_fits(pattern, rest) && !excluded_by_glob(graph, target, part->glob, rest)) {
            if (!add_own(maker, target_index, file_index, part->field)) return false;
        }
    }
    return true;
}

static bool link_pattern(buildgraph_maker *maker, uint32_t target_index, const buildgraph_part *part) {
    buildgraph *graph = maker->graph;
    buildgraph_target *target = &graph->targets[target_index];
    core_str_t folder = buildgraph_text(graph, graph->packages[target->package].path);
    char prefix_bytes[BUILDGRAPH_PATH_MOST];
    if (buildgraph_pattern_bad(graph, target, part)) {
        target->unsure |= BUILDGRAPH_NAME_MISSING;
        return true;
    }
    if (folder.len == 0) return link_pattern_in(maker, target_index, part, (core_str_t){0});
    if (folder.len >= BUILDGRAPH_PATH_MOST) return true;
    memcpy(prefix_bytes, folder.ptr, folder.len);
    prefix_bytes[folder.len] = '/';
    return link_pattern_in(maker, target_index, part, (core_str_t){prefix_bytes, folder.len + 1u});
}

static bool link_target_parts(buildgraph_maker *maker, uint32_t target_index) {
    buildgraph *graph = maker->graph;
    buildgraph_target *target = &graph->targets[target_index];
    target->first_own = graph->own_count;
    for (uint32_t offset = 0; offset < target->part_count; offset++) {
        uint32_t part_index = target->first_part + offset;
        const buildgraph_part *part = &graph->parts[part_index];
        if (part->sort == BUCKREAD_LEFT_OUT) continue;
        if (part->sort == BUCKREAD_PATTERN) {
            if (!link_pattern(maker, target_index, part)) return false;
        } else {
            uint32_t file_index = buildgraph_part_file(graph, target_index, part_index);
            if (file_index == BUILDGRAPH_NONE) target->unsure |= BUILDGRAPH_NAME_MISSING;
            else if (!add_own(maker, target_index, file_index, part->field)) return false;
        }
    }
    return true;
}

static void link_target_uses(buildgraph *graph, uint32_t target_index) {
    buildgraph_target *target = &graph->targets[target_index];
    for (uint32_t offset = 0; offset < target->use_count; offset++) {
        buildgraph_use *use = &graph->uses[target->first_use + offset];
        if (use->cell != 0u) {
            use->target = BUILDGRAPH_NONE;
            continue;
        }
        use->target = buildgraph_target_at(graph, buildgraph_text(graph, use->package), buildgraph_text(graph, use->name));
        if (use->target == BUILDGRAPH_NONE) target->unsure |= BUILDGRAPH_NAME_MISSING;
    }
}

static void count_users(buildgraph_maker *maker) {
    buildgraph *graph = maker->graph;
    memset(maker->work->stamp, 0, graph->target_count * sizeof maker->work->stamp[0]);
    for (uint32_t from = 0; from < graph->target_count; from++) {
        const buildgraph_target *target = &graph->targets[from];
        for (uint32_t offset = 0; offset < target->use_count; offset++) {
            uint32_t onto = graph->uses[target->first_use + offset].target;
            if (onto == BUILDGRAPH_NONE || maker->work->stamp[onto] == from + 1u) continue;
            maker->work->stamp[onto] = from + 1u;
            graph->targets[onto].user_count++;
        }
    }
}

static bool place_user_starts(buildgraph_maker *maker) {
    buildgraph *graph = maker->graph;
    uint32_t sum = 0;
    for (uint32_t onto = 0; onto < graph->target_count; onto++) {
        graph->targets[onto].first_user = sum;
        sum += graph->targets[onto].user_count;
        graph->targets[onto].user_count = 0u;
    }
    if (sum > BUILDGRAPH_USES) return buildgraph_refuse(maker, BUILDGRAPH_FULL, (core_str_t){0});
    graph->user_count = sum;
    return true;
}

static void fill_users(buildgraph_maker *maker) {
    buildgraph *graph = maker->graph;
    memset(maker->work->stamp, 0, graph->target_count * sizeof maker->work->stamp[0]);
    for (uint32_t from = 0; from < graph->target_count; from++) {
        const buildgraph_target *target = &graph->targets[from];
        for (uint32_t offset = 0; offset < target->use_count; offset++) {
            uint32_t onto = graph->uses[target->first_use + offset].target;
            buildgraph_target *other;
            if (onto == BUILDGRAPH_NONE || maker->work->stamp[onto] == from + 1u) continue;
            maker->work->stamp[onto] = from + 1u;
            other = &graph->targets[onto];
            graph->users[other->first_user + other->user_count] = from;
            other->user_count++;
        }
    }
}

static bool build_users(buildgraph_maker *maker) {
    count_users(maker);
    if (!place_user_starts(maker)) return false;
    fill_users(maker);
    return true;
}

bool buildgraph_link(buildgraph_maker *maker) {
    buildgraph *graph = maker->graph;
    core_str_t root = {0};
    includes_port port = {graph, port_has, NULL, &root, 1u};
    for (uint32_t file_index = 0; file_index < graph->file_count; file_index++) {
        graph->files[file_index].package = buildgraph_package_of(graph, buildgraph_text(graph, graph->files[file_index].path));
        link_file_includes(graph, &port, file_index);
    }
    for (uint32_t target_index = 0; target_index < graph->target_count; target_index++) {
        if (!link_target_parts(maker, target_index)) return false;
        link_target_uses(graph, target_index);
    }
    return build_users(maker);
}
