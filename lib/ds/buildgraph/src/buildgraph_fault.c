#include <stdint.h>

#include "lib/ds/buildgraph/src/buildgraph_internal.h"

typedef struct fault_sink {
    buildgraph_fault *faults;
    uint32_t room;
    uint32_t count;
} fault_sink;

static void put_fault(fault_sink *sink, buildgraph_fault item) {
    if (sink->faults != NULL && sink->count < sink->room) sink->faults[sink->count] = item;
    sink->count++;
}

static void target_part_faults(const buildgraph *graph, uint32_t target_index, fault_sink *sink) {
    const buildgraph_target *target = &graph->targets[target_index];
    for (uint32_t offset = 0; offset < target->part_count; offset++) {
        uint32_t part_index = target->first_part + offset;
        const buildgraph_part *part = &graph->parts[part_index];
        if (part->sort == BUCKREAD_LEFT_OUT) continue;
        if (part->sort == BUCKREAD_PATTERN) {
            if (buildgraph_pattern_bad(graph, target, part)) {
                put_fault(sink, (buildgraph_fault){target_index, offset, BUILDGRAPH_BAD_GLOB});
            }
        } else if (buildgraph_part_file(graph, target_index, part_index) == BUILDGRAPH_NONE) {
            put_fault(sink, (buildgraph_fault){target_index, offset, BUILDGRAPH_NO_FILE});
        }
    }
}

uint32_t buildgraph_faults(const buildgraph *graph, buildgraph_fault *faults, uint32_t room) {
    fault_sink sink = {faults, room, 0u};
    for (uint32_t target_index = 0; target_index < graph->target_count; target_index++) {
        const buildgraph_target *target = &graph->targets[target_index];
        target_part_faults(graph, target_index, &sink);
        for (uint32_t offset = 0; offset < target->use_count; offset++) {
            const buildgraph_use *use = &graph->uses[target->first_use + offset];
            if (use->cell == 0u && use->target == BUILDGRAPH_NONE) {
                put_fault(&sink, (buildgraph_fault){target_index, offset, BUILDGRAPH_NO_TARGET});
            }
        }
    }
    return sink.count;
}

static uint32_t next_in_circle(const buildgraph *graph, uint32_t target_index) {
    const buildgraph_target *target = &graph->targets[target_index];
    for (uint32_t offset = 0; offset < target->use_count; offset++) {
        uint32_t onto = graph->uses[target->first_use + offset].target;
        if (onto != BUILDGRAPH_NONE && (graph->targets[onto].unsure & BUILDGRAPH_IN_CIRCLE) != 0u) return onto;
    }
    return BUILDGRAPH_NONE;
}

static uint32_t first_marked(const buildgraph *graph) {
    for (uint32_t index = 0; index < graph->target_count; index++) {
        if ((graph->targets[index].unsure & BUILDGRAPH_IN_CIRCLE) != 0u) return index;
    }
    return BUILDGRAPH_NONE;
}

static uint32_t smallest_in_circle(const buildgraph *graph, uint32_t start) {
    uint32_t low = start;
    uint32_t place = next_in_circle(graph, start);
    uint32_t steps = 0;
    while (place != start) {
        if (place == BUILDGRAPH_NONE || steps >= graph->target_count) return BUILDGRAPH_NONE;
        if (place < low) low = place;
        place = next_in_circle(graph, place);
        steps++;
    }
    return low;
}

uint32_t buildgraph_circle(const buildgraph *graph, uint32_t *targets, uint32_t room) {
    uint32_t place = first_marked(graph);
    uint32_t low;
    uint32_t length = 0;
    if (place == BUILDGRAPH_NONE) return 0u;
    for (uint32_t step = 0; step < graph->target_count; step++) {
        place = next_in_circle(graph, place);
        if (place == BUILDGRAPH_NONE) return 0u;
    }
    low = smallest_in_circle(graph, place);
    if (low == BUILDGRAPH_NONE) return 0u;
    place = low;
    do {
        if (targets != NULL && length < room) targets[length] = place;
        length++;
        place = next_in_circle(graph, place);
    } while (place != low && place != BUILDGRAPH_NONE && length <= graph->target_count);
    return length;
}
