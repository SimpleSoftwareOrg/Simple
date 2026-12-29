#ifndef LIB_SIM_LANDWORLD_LANDSCORE_H
#define LIB_SIM_LANDWORLD_LANDSCORE_H

#include "lib/sim/landworld/landworld.h"

typedef enum { LANDSCORE_NOTHING = 0, LANDSCORE_LANDED, LANDSCORE_SENT_BACK, LANDSCORE_WRONGLY_SENT_BACK } landscore_fate;

typedef struct landscore {
    uint32_t landed;
    uint32_t landed_unsteady;
    uint32_t wrong_landings;
    uint32_t sent_back;
    uint32_t wrongly_sent_back;
    uint32_t taken_back;
    uint32_t left_over;
    uint32_t builds;
    uint32_t runs;
    uint64_t build_work_s;
    uint64_t run_work_s;
    uint32_t wait_median_s;
    uint32_t wait_90th_s;
    uint32_t wait_longest_s;
    uint64_t builds_each_permille;
    uint64_t build_work_each_s;
    uint32_t wait_count;
    uint32_t waits_s[LANDWORLD_ROWS];
    landscore_fate fates[LANDWORLD_ROWS];
} landscore;

__attribute__((warn_unused_result)) bool landscore_landed(landscore *score, const landworld *world, const landworld_stack *stack);
__attribute__((warn_unused_result)) bool landscore_sent_back(landscore *score, const landworld *world, uint16_t change);
void landscore_built(landscore *score, const landworld_answer *answer);
void landscore_ran(landscore *score, const landworld_answer *answer);
void landscore_end(landscore *score, const landworld *world);

#endif
