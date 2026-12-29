#ifndef LIB_SIM_LANDWORLD_SRC_LANDWORLD_INSIDE_H
#define LIB_SIM_LANDWORLD_SRC_LANDWORLD_INSIDE_H

#include "lib/sim/landworld/landworld.h"

enum { LANDWORLD_SET_BITS = 64, LANDWORLD_PERMILLE = 1000 };

typedef struct landworld_truth {
    uint64_t red[LANDWORLD_CHECKS / LANDWORLD_SET_BITS];
    uint64_t unsteady[LANDWORLD_CHECKS / LANDWORLD_SET_BITS];
} landworld_truth;

__attribute__((warn_unused_result)) bool landworld_has(const uint64_t *set, uint32_t check);
void landworld_put(uint64_t *set, uint32_t check);
void landworld_find(const landworld *world, const landworld_stack *stack, landworld_truth *truth);

#endif
