#include <string.h>

#include "lib/sim/landworld/src/landworld_inside.h"

bool landworld_has(const uint64_t *set, uint32_t check) {
    return (set[check / LANDWORLD_SET_BITS] >> check % LANDWORLD_SET_BITS & 1u) != 0;
}

void landworld_put(uint64_t *set, uint32_t check) {
    set[check / LANDWORLD_SET_BITS] |= 1ull << check % LANDWORLD_SET_BITS;
}

static bool in_tree(const landworld *world, const landworld_stack *stack, uint32_t change) {
    if (world->in_main[change]) return true;
    for (uint32_t place = 0; place < stack->count; place++) {
        if (stack->changes[place] == change) return true;
    }
    return false;
}

void landworld_find(const landworld *world, const landworld_stack *stack, landworld_truth *truth) {
    memset(truth, 0, sizeof *truth);
    for (uint32_t change = 0; change < world->plan->config.changes + world->plan->added; change++) {
        const landworld_change *row = &world->plan->changes[change];
        bool ready = row->effect == LANDWORLD_BREAKS || in_tree(world, stack, row->partner) == (row->effect == LANDWORLD_BREAKS_WITH);
        if (row->effect == LANDWORLD_HARMLESS || !in_tree(world, stack, change)) continue;
        if (row->effect == LANDWORLD_UNSTEADIES) landworld_put(truth->unsteady, row->check);
        else if (ready) landworld_put(truth->red, row->check);
    }
}

bool landworld_red(const landworld *world, const landworld_stack *stack, uint32_t check) {
    landworld_truth truth;
    if (check >= world->plan->config.checks || !landworld_is_stack(world, stack)) return false;
    landworld_find(world, stack, &truth);
    return landworld_has(truth.red, check);
}
