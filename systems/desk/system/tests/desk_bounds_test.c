#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/desk/system/desk_system.h"
#include "systems/desk/system/tests/desk_sys_kit.h"

enum {
    DESK_BOUND_STEP_POWER = 2097152
};

static desk_sys_kit bounds_kit;

static uint64_t desk_bounds_largest(void) {
    uint64_t largest = evplan_step_bound(&bounds_kit.plan, 0u, EV_KIND_STARTED, false);
    uint64_t refused = evplan_step_bound(&bounds_kit.plan, 0u, EV_KIND_STEP_REFUSED, true);
    if (refused > largest) largest = refused;
    for (uint16_t index = 0; index < desk_system.input_count; index++) {
        uint64_t value = evplan_step_bound(&bounds_kit.plan, 0u, desk_system.inputs[index].kind, false);
        if (value > largest) largest = value;
    }
    return largest;
}

static void t_desk_bounds_fit_step_and_inbox(ctest_t *test) {
    uint64_t largest;
    uint64_t power = 1u;
    uint64_t largest_input;
    CHECK(test, desk_sys_kit_open(&bounds_kit));
    largest = desk_bounds_largest();
    CHECK(test, largest > 0u);
    CHECK(test, largest + EV_STEP_REFUSAL_BYTES <= desk_system.step_bytes);
    CHECK_EQ_U64(test, evplan_step_bytes(&bounds_kit.plan, 0u), desk_system.step_bytes);
    while (power < largest + EV_STEP_REFUSAL_BYTES) power *= 2u;
    CHECK_EQ_U64(test, power, DESK_BOUND_STEP_POWER);
    CHECK_EQ_U64(test, desk_system.step_bytes, 2097152);
    largest_input = evplan_largest_input(&bounds_kit.plan, 0u);
    CHECK(test, largest_input <= desk_system.inbox_bytes);
    CHECK_EQ_U64(test, desk_system.inbox_bytes, 131072);
    CHECK_EQ_U64(test, desk_system.inbox_inputs, 4);
}

static void t_desk_bounds_print_zero_refusal(ctest_t *test) {
    CHECK(test, desk_sys_kit_open(&bounds_kit));
    CHECK_EQ_U64(test, evplan_step_bound(&bounds_kit.plan, 0u, EV_KIND_STEP_REFUSED, true), 96);
    CHECK(test, evplan_step_bound(&bounds_kit.plan, 0u, WORK_RUN_WANTED, false) <= 2097152);
    CHECK(test, evplan_step_bound(&bounds_kit.plan, 0u, WORK_TICK, false) <= 2097152);
    CHECK(test, evplan_step_bound(&bounds_kit.plan, 0u, GUEST_INPUT_TYPE_WANTED, false) <= 2097152);
}

CTEST_SUITE("desk_bounds",
            {"desk_bounds_fit_step_and_inbox", t_desk_bounds_fit_step_and_inbox},
            {"desk_bounds_print_zero_refusal", t_desk_bounds_print_zero_refusal})
