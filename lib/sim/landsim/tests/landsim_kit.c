#include "lib/sim/landsim/tests/landsim_kit.h"
#include "lib/sim/testfit/testfit.h"

#include <string.h>

landworld_plan kit_plan;
landworld kit_world;
landscore kit_score;
landsim kit_sim;
landsim_setup kit_setup;
landsim_record kit_log[KIT_RECORDS];

void kit_small(uint32_t changes) {
    memset(&kit_plan, 0, sizeof kit_plan);
    kit_plan.config = (landworld_config){.seed = 7, .packages = KIT_CHECKS, .checks = KIT_CHECKS, .changes = changes,
                                         .changes_an_hour = 1, .machines = 3, .build_fixed_s = KIT_FIXED_S};
    for (uint16_t check = 0; check < KIT_CHECKS; check++) kit_plan.checks[check] = (landworld_check){.package = check, .run_s = KIT_RUN_S};
    for (uint32_t change = 0; change < changes; change++) {
        kit_plan.changes[change] = (landworld_change){.edits = 1ull << change % KIT_CHECKS, .arrives_s = KIT_ARRIVES_S};
    }
    kit_setup = (landsim_setup){.blame = landblame_next, .next_build = landrule_next_build, .may_land = landrule_may_land,
                                .log = kit_log, .capacity = KIT_RECORDS, .machine_slots = 1, .ends_s = KIT_ENDS_S};
}

void kit_plant(uint32_t change, landworld_effect effect, uint32_t check, uint32_t partner) {
    landworld_change *row = &kit_plan.changes[change];
    row->edits |= 1ull << check;
    row->effect = effect;
    row->check = testfit_u16(check);
    row->partner = testfit_u16(partner);
}

bool landsim_kit_run(void) {
    return landworld_start(&kit_world, &kit_plan) && landsim_run(&kit_sim, &kit_world, &kit_setup, &kit_score) &&
           kit_world.now_s == kit_setup.ends_s;
}

uint32_t landsim_kit_next(landline_kind kind, uint32_t from) {
    while (from < kit_sim.records && (kit_log[from].kind != LANDSIM_FACT || kit_log[from].fact.kind != kind)) from++;
    return from;
}

uint32_t landsim_kit_count(landline_kind kind) {
    uint32_t count = 0;
    for (uint32_t index = landsim_kit_next(kind, 0); index < kit_sim.records; index = landsim_kit_next(kind, index + 1u)) count++;
    return count;
}

uint32_t kit_seat_of(uint32_t change) {
    uint32_t index = landsim_kit_next(LANDLINE_JOINED, 0);
    while (index < kit_sim.records && kit_log[index].fact.change != change) index = landsim_kit_next(LANDLINE_JOINED, index + 1u);
    return index < kit_sim.records ? kit_log[index].fact.seat : 0;
}

uint32_t kit_landed_s(uint32_t change) {
    for (uint32_t move = 1; move < kit_world.move_count; move++) {
        for (uint32_t place = kit_world.moves[move - 1u].change_count; place < kit_world.moves[move].change_count; place++) {
            if (kit_world.main[place] == change) return kit_world.moves[move].at_s;
        }
    }
    return 0;
}
