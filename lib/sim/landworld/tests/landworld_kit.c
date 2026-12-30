#include "lib/sim/landworld/tests/landworld_kit.h"

#include <string.h>

landworld_plan kit_plan;
landworld kit_world;

void kit_plan_small(void) {
    static const uint16_t run_s[KIT_CHECKS] = {30, 30, 20, 11};
    memset(&kit_plan, 0, sizeof kit_plan);
    kit_plan.config = (landworld_config){.seed = 7, .packages = KIT_CHECKS, .checks = KIT_CHECKS, .changes = KIT_CHANGES,
                                         .changes_an_hour = 1, .machines = 2, .build_fixed_s = KIT_FIXED_S};
    kit_plan.uses[KIT_MIDDLE] = 1u << KIT_BOTTOM;
    kit_plan.uses[KIT_TOP] = 1u << KIT_MIDDLE;
    for (uint16_t check = 0; check < KIT_CHECKS; check++) kit_plan.checks[check] = (landworld_check){.package = check, .run_s = run_s[check]};
    for (uint32_t change = 0; change < KIT_CHANGES; change++) {
        kit_plan.changes[change] = (landworld_change){.edits = 1ull << change % KIT_CHECKS, .arrives_s = (change + 1u) * 10u};
    }
}

bool kit_start_small(void) {
    return landworld_start(&kit_world, &kit_plan) && landworld_advance(&kit_world, KIT_LATEST_S);
}

landworld_stack kit_stack(uint32_t count, const uint16_t *changes) {
    landworld_stack stack = {.count = count};
    for (uint32_t place = 0; place < count; place++) stack.changes[place] = changes[place];
    return stack;
}

bool landworld_kit_build(uint32_t count, const uint16_t *changes, uint32_t slots, landworld_answer *answer) {
    landworld_order order = {.stack = kit_stack(count, changes), .slots = slots};
    return landworld_build(&kit_world, &order, answer) == LANDWORLD_OK;
}

bool kit_build_and_keep(uint32_t count, const uint16_t *changes, landworld_answer *answer) {
    if (!landworld_kit_build(count, changes, 1, answer)) return false;
    landworld_keep(&kit_world, answer);
    return true;
}
