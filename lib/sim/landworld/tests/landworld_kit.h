#ifndef LIB_SIM_LANDWORLD_TESTS_LANDWORLD_KIT_H
#define LIB_SIM_LANDWORLD_TESTS_LANDWORLD_KIT_H

#include "lib/sim/landworld/landworld.h"

enum { KIT_FIXED_S = 60, KIT_CHANGES = 20, KIT_LATEST_S = 200 };
enum { KIT_BOTTOM = 0, KIT_MIDDLE = 1, KIT_TOP = 2, KIT_ASIDE = 3, KIT_CHECKS = 4 };

extern landworld_plan kit_plan;
extern landworld kit_world;

void kit_plan_small(void);
__attribute__((warn_unused_result)) bool kit_start_small(void);
__attribute__((warn_unused_result)) landworld_stack kit_stack(uint32_t count, const uint16_t *changes);
__attribute__((warn_unused_result)) bool landworld_kit_build(uint32_t count, const uint16_t *changes, uint32_t slots, landworld_answer *answer);
__attribute__((warn_unused_result)) bool kit_build_and_keep(uint32_t count, const uint16_t *changes, landworld_answer *answer);

#endif
