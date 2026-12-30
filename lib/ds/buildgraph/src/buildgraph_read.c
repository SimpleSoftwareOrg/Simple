#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/buildgraph/src/buildgraph_internal.h"

enum { ENDING = sizeof ".c" - 1 };

static bool is_source_file(core_str_t path) {
    if (path.len < ENDING || path.ptr[path.len - ENDING] != '.') return false;
    return path.ptr[path.len - 1u] == 'c' || path.ptr[path.len - 1u] == 'h';
}

static bool bad_path(const buildgraph_entry *entry, core_str_t previous, bool first) {
    if (entry->path.len == 0 || entry->path.len > BUILDGRAPH_PATH_MOST) return true;
    if (core_str_starts_with(entry->path, core_str_from_cstr("gate/"))) return true;
    return !first && buildgraph_compare(previous, entry->path) != BUILDGRAPH_BEFORE;
}

static bool add_include(buildgraph_maker *maker, uint32_t file_index, core_str_t name, uint32_t kind) {
    buildgraph *graph = maker->graph;
    buildgraph_file *file = &graph->files[file_index];
    buildgraph_include *row;
    uint32_t text;
    if (graph->include_count >= BUILDGRAPH_INCLUDES) {
        return buildgraph_refuse(maker, BUILDGRAPH_FULL, maker->source->files[file_index].path);
    }
    text = buildgraph_put_text(maker, name);
    if (maker->answer.code != BUILDGRAPH_MADE) return false;
    row = &graph->includes[graph->include_count];
    row->name = text;
    row->kind = kind;
    row->file = BUILDGRAPH_NONE;
    graph->include_count++;
    file->include_count++;
    return true;
}

static bool keep_includes(buildgraph_maker *maker, uint32_t file_index, const buildgraph_file *old_file) {
    maker->graph->files[file_index].unsafe = old_file->unsafe;
    for (uint32_t offset = 0; offset < old_file->include_count; offset++) {
        const buildgraph_include *old_row = &maker->old->includes[old_file->first_include + offset];
        core_str_t name = buildgraph_text(maker->old, old_row->name);
        if (!add_include(maker, file_index, name, old_row->kind)) return false;
    }
    return true;
}

static bool read_includes(buildgraph_maker *maker, uint32_t file_index) {
    core_str_t path = maker->source->files[file_index].path;
    core_str_t text = {0};
    includes_answer said;
    if (maker->source->read == NULL || !maker->source->read(maker->source->context, path, &text)) {
        return buildgraph_refuse(maker, BUILDGRAPH_GONE, path);
    }
    maker->answer.read++;
    said = includes_read(text, maker->work->includes, INCLUDES_ROWS);
    maker->graph->files[file_index].unsafe = said.code != INCLUDES_READ ? 1u : 0u;
    for (uint32_t index = 0; index < said.count; index++) {
        const includes_row *row = &maker->work->includes[index];
        if (row->kind > INCLUDES_ANGLED) {
            maker->graph->files[file_index].unsafe = 1u;
        } else if (!add_include(maker, file_index, row->name, (uint32_t)row->kind)) {
            return false;
        }
    }
    return true;
}

static bool same_content(const buildgraph_file *old_file, const buildgraph_entry *entry) {
    return memcmp(old_file->content.bytes, entry->content.bytes, BUILDGRAPH_DIGEST_BYTES) == 0;
}

static bool add_file(buildgraph_maker *maker, uint32_t file_index) {
    buildgraph *graph = maker->graph;
    const buildgraph_entry *entry = &maker->source->files[file_index];
    buildgraph_file *file;
    uint32_t old_index = maker->old != NULL ? buildgraph_file_at(maker->old, entry->path) : BUILDGRAPH_NONE;
    if (graph->file_count >= BUILDGRAPH_FILES) return buildgraph_refuse(maker, BUILDGRAPH_FULL, entry->path);
    file = &graph->files[graph->file_count];
    file->content = entry->content;
    file->path = buildgraph_put_text(maker, entry->path);
    if (maker->answer.code != BUILDGRAPH_MADE) return false;
    file->package = BUILDGRAPH_NONE;
    file->first_include = graph->include_count;
    graph->file_count++;
    if (old_index != BUILDGRAPH_NONE && same_content(&maker->old->files[old_index], entry)) {
        return keep_includes(maker, file_index, &maker->old->files[old_index]);
    }
    return is_source_file(entry->path) ? read_includes(maker, file_index) : true;
}

bool buildgraph_read_files(buildgraph_maker *maker) {
    core_str_t previous = {0};
    for (uint32_t index = 0; index < maker->source->file_count; index++) {
        const buildgraph_entry *entry = &maker->source->files[index];
        if (bad_path(entry, previous, index == 0)) {
            return buildgraph_refuse(maker, BUILDGRAPH_NOT_SORTED, entry->path);
        }
        if (!add_file(maker, index)) return false;
        previous = entry->path;
    }
    return true;
}
