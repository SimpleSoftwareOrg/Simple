#ifndef LIB_SIM_PLACESIM_SRC_PLACESIM_INTERNAL_H
#define LIB_SIM_PLACESIM_SRC_PLACESIM_INTERNAL_H

#include <stdint.h>

#include "lib/sim/placesim/placesim.h"

enum { PLACESIM_WHOLE = 1000 };

static const uint32_t PLACESIM_NO_JOB = UINT32_MAX;
static const uint64_t PLACESIM_NEVER = UINT64_MAX;

static inline uint64_t placesim_smaller(uint64_t left, uint64_t right) {
    return left < right ? left : right;
}

void placesim_begin(placesim *sim, uint32_t machine, const placerule_job *job);
void placesim_end_due(placesim *sim, uint32_t machine);
void placesim_release_due(placesim *sim, uint32_t machine);
void placesim_enter(placesim *sim, uint32_t job);
void placesim_place(placesim *sim);
void placesim_finish(placesim *sim, placesim_result *result);

#endif
