#ifndef LIB_SIM_LANDSIM_TESTS_LANDSIM_KIT_H
#define LIB_SIM_LANDSIM_TESTS_LANDSIM_KIT_H

#include "lib/sim/landsim/landsim.h"

enum { KIT_RECORDS = 32768, KIT_CHECKS = 8, KIT_ARRIVES_S = 100, KIT_FIXED_S = 60, KIT_RUN_S = 30, KIT_ENDS_S = 40000 };

extern landworld_plan kit_plan;
extern landworld kit_world;
extern landscore kit_score;
extern landsim kit_sim;
extern landsim_setup kit_setup;
extern landsim_record kit_log[KIT_RECORDS];

void kit_small(uint32_t changes);
void kit_plant(uint32_t change, landworld_effect effect, uint32_t check, uint32_t partner);
__attribute__((warn_unused_result)) bool landsim_kit_run(void);
__attribute__((warn_unused_result)) uint32_t landsim_kit_next(landline_kind kind, uint32_t from);
__attribute__((warn_unused_result)) uint32_t landsim_kit_count(landline_kind kind);
__attribute__((warn_unused_result)) uint32_t kit_seat_of(uint32_t change);
__attribute__((warn_unused_result)) uint32_t kit_landed_s(uint32_t change);

#endif
