#ifndef LIB_SIM_PLACESIM_TESTS_PLACESIM_MOVING_KIT_H
#define LIB_SIM_PLACESIM_TESTS_PLACESIM_MOVING_KIT_H

#include <stdint.h>

#include "lib/sim/placesim/placesim.h"
#include "lib/sim/placesim/tests/placesim_kit.h"

enum { PLACESIM_MOVING_SETS = 8, PLACESIM_MOVING_SPACE = 1000000 };

static const uint32_t PLACESIM_MOVING_WIDE = 4000000000u;

__attribute__((warn_unused_result)) placesim_moving *placesim_moving_begin(void);
__attribute__((warn_unused_result)) placesim_machine *placesim_moving_machine(placesim_pace pace);
void placesim_moving_set(uint32_t set_kib);
__attribute__((warn_unused_result)) demand *placesim_moving_job(uint64_t asked_ms, uint32_t set, uint32_t written_kib);
void placesim_moving_reader(uint64_t asked_ms, uint32_t disk_kib);
__attribute__((warn_unused_result)) placesim_rc placesim_moving_run(placesim_result *result);
__attribute__((warn_unused_result)) const placesim_loads *placesim_moving_loads(void);

#endif
