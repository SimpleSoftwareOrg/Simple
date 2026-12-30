#include <stdint.h>

#include "lib/ds/buildgraph/src/buildgraph_internal.h"

static uint32_t count_uses_to(const buildgraph *graph, uint32_t from, uint32_t onto) {
    const buildgraph_target *target = &graph->targets[from];
    uint32_t hits = 0;
    for (uint32_t offset = 0; offset < target->use_count; offset++) {
        if (graph->uses[target->first_use + offset].target == onto) hits++;
    }
    return hits;
}

static void init_waits(buildgraph_maker *maker, uint32_t *order_count) {
    const buildgraph *graph = maker->graph;
    for (uint32_t index = 0; index < graph->target_count; index++) {
        const buildgraph_target *target = &graph->targets[index];
        uint32_t waits = 0;
        for (uint32_t offset = 0; offset < target->use_count; offset++) {
            if (graph->uses[target->first_use + offset].target != BUILDGRAPH_NONE) waits++;
        }
        maker->work->waits[index] = waits;
        if (waits == 0u) {
            maker->work->order[*order_count] = index;
            (*order_count)++;
        }
    }
}

void buildgraph_order(buildgraph_maker *maker, uint32_t *order_count) {
    buildgraph *graph = maker->graph;
    *order_count = 0u;
    init_waits(maker, order_count);
    for (uint32_t place = 0; place < *order_count; place++) {
        uint32_t ready = maker->work->order[place];
        const buildgraph_target *target = &graph->targets[ready];
        for (uint32_t offset = 0; offset < target->user_count; offset++) {
            uint32_t user = graph->users[target->first_user + offset];
            maker->work->waits[user] -= count_uses_to(graph, user, ready);
            if (maker->work->waits[user] == 0u) {
                maker->work->order[*order_count] = user;
                (*order_count)++;
            }
        }
    }
    for (uint32_t index = 0; index < graph->target_count; index++) {
        if (maker->work->waits[index] != 0u) graph->targets[index].unsure |= BUILDGRAPH_IN_CIRCLE;
    }
}
