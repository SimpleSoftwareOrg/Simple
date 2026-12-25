#ifndef LIB_SIM_PLACESIM_SRC_PLACESIM_INTERNAL_H
#define LIB_SIM_PLACESIM_SRC_PLACESIM_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/placesim/placesim.h"

enum { PLACESIM_WHOLE = 1000, PLACESIM_MILLION = 1000000, PLACESIM_KIB = 1024 };

static const uint32_t PLACESIM_NO_JOB = UINT32_MAX;
static const uint64_t PLACESIM_NEVER = UINT64_MAX;

static inline uint64_t placesim_smaller(uint64_t left, uint64_t right) {
    return left < right ? left : right;
}

static inline uint32_t placesim_run_of(const demand *truth) {
    return truth->run_ms == 0 ? 1 : truth->run_ms;
}

void placesim_share_out(placesim *sim, uint32_t machine);
void placesim_pace_job(placesim *sim, uint32_t machine, uint32_t job);
uint64_t placesim_free_link(const placesim *sim, uint32_t machine);
void placesim_files_begin(placesim *sim, uint32_t machine, uint32_t job);
void placesim_files_arrive(placesim *sim, uint32_t machine);
void placesim_files_end(placesim *sim, uint32_t machine, uint32_t job);
void placesim_files_make_room(placesim *sim, uint32_t machine);
uint64_t placesim_files_missing(const placesim *sim, uint32_t machine, uint32_t job);
bool placesim_moving_holds(const placesim_plan *plan);
void placesim_begin(placesim *sim, uint32_t machine, const placerule_job *job);
void placesim_end_due(placesim *sim, uint32_t machine);
void placesim_release_due(placesim *sim, uint32_t machine);
void placesim_enter(placesim *sim, uint32_t job);
void placesim_place(placesim *sim);
void placesim_finish(placesim *sim, placesim_result *result);

#endif
