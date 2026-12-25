#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/buildgraph/src/buildgraph_internal.h"

static bool sum_file_rows(buildgraph_maker *maker) {
    const buildgraph *graph = maker->graph;
    buildgraph_sum *sum = &maker->work->sum;
    for (uint32_t file_index = 0; file_index < graph->file_count; file_index++) {
        const buildgraph_file *file = &graph->files[file_index];
        buildgraph_sum_start(sum);
        buildgraph_sum_text(sum, buildgraph_text(graph, file->path));
        buildgraph_sum_bytes(sum, file->content.bytes, BUILDGRAPH_DIGEST_BYTES);
        if (!buildgraph_sum_end(sum, &maker->work->rows[file_index])) {
            return buildgraph_refuse(maker, BUILDGRAPH_NO_HASH, maker->source->files[file_index].path);
        }
    }
    return true;
}

static uint32_t gather_owns(buildgraph_maker *maker, const buildgraph_target *target, uint32_t mark) {
    const buildgraph *graph = maker->graph;
    uint32_t count = 0;
    for (uint32_t offset = 0; offset < target->own_count; offset++) {
        uint32_t file_index = graph->owns[target->first_own + offset].file;
        if (maker->work->seen[file_index] == mark) continue;
        maker->work->seen[file_index] = mark;
        maker->work->line[count] = file_index;
        count++;
    }
    return count;
}

static uint32_t gather_closure(buildgraph_maker *maker, uint32_t target_index) {
    const buildgraph *graph = maker->graph;
    buildgraph_target *target = &maker->graph->targets[target_index];
    uint32_t mark = target_index + 1u;
    uint32_t count = gather_owns(maker, target, mark);
    for (uint32_t place = 0; place < count; place++) {
        const buildgraph_file *file = &graph->files[maker->work->line[place]];
        if (file->unsafe != 0u) target->unsure |= BUILDGRAPH_UNSAFE_FILE;
        for (uint32_t offset = 0; offset < file->include_count; offset++) {
            uint32_t next = graph->includes[file->first_include + offset].file;
            if (next == BUILDGRAPH_NONE || maker->work->seen[next] == mark) continue;
            maker->work->seen[next] = mark;
            maker->work->line[count] = next;
            count++;
        }
    }
    return count;
}

static void mark_below(buildgraph *graph, buildgraph_target *target) {
    for (uint32_t offset = 0; offset < target->use_count; offset++) {
        uint32_t onto = graph->uses[target->first_use + offset].target;
        if (onto != BUILDGRAPH_NONE && graph->targets[onto].unsure != BUILDGRAPH_SURE) {
            target->unsure |= BUILDGRAPH_UNSURE_BELOW;
        }
    }
}

static void sum_target_inputs(buildgraph_maker *maker, const buildgraph_target *target, uint32_t count) {
    const buildgraph *graph = maker->graph;
    buildgraph_sum *sum = &maker->work->sum;
    buildgraph_sum_start(sum);
    buildgraph_sum_bytes(sum, graph->rules.bytes, BUILDGRAPH_DIGEST_BYTES);
    buildgraph_sum_bytes(sum, target->declared.bytes, BUILDGRAPH_DIGEST_BYTES);
    buildgraph_sum_number(sum, count);
    for (uint32_t place = 0; place < count; place++) {
        buildgraph_sum_bytes(sum, maker->work->rows[maker->work->line[place]].bytes, BUILDGRAPH_DIGEST_BYTES);
    }
    for (uint32_t offset = 0; offset < target->use_count; offset++) {
        uint32_t onto = graph->uses[target->first_use + offset].target;
        if (onto != BUILDGRAPH_NONE) buildgraph_sum_bytes(sum, graph->targets[onto].digest.bytes, BUILDGRAPH_DIGEST_BYTES);
    }
}

static bool digest_target(buildgraph_maker *maker, uint32_t target_index) {
    buildgraph_target *target = &maker->graph->targets[target_index];
    uint32_t count = gather_closure(maker, target_index);
    mark_below(maker->graph, target);
    if (target->unsure != BUILDGRAPH_SURE) {
        memset(target->digest.bytes, 0, sizeof target->digest.bytes);
        return true;
    }
    sum_target_inputs(maker, target, count);
    return buildgraph_sum_end(&maker->work->sum, &target->digest)
               ? true
               : buildgraph_refuse(maker, BUILDGRAPH_NO_HASH, (core_str_t){0});
}

bool buildgraph_digests(buildgraph_maker *maker, uint32_t order_count) {
    if (!sum_file_rows(maker)) return false;
    for (uint32_t place = 0; place < order_count; place++) {
        if (!digest_target(maker, maker->work->order[place])) return false;
    }
    return true;
}
