#ifndef LIB_SIM_PLACESIM_SRC_PLACESIM_INTERNAL_H
#define LIB_SIM_PLACESIM_SRC_PLACESIM_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "lib/sim/placesim/placesim.h"

enum { PLACESIM_WHOLE = 1000, PLACESIM_MILLION = 1000000, PLACESIM_KIB = 1024, PLACESIM_HOUR_MS = 3600000 };

static const uint32_t PLACESIM_NO_JOB = UINT32_MAX;
static const uint64_t PLACESIM_NEVER = UINT64_MAX;

__attribute__((warn_unused_result)) static inline uint64_t placesim_smaller(uint64_t left, uint64_t right) {
    return left < right ? left : right;
}

__attribute__((warn_unused_result)) static inline uint64_t placesim_passed_us(int64_t from_us, int64_t until_us) {
    return until_us > from_us ? (uint64_t)until_us - (uint64_t)from_us : 0;
}

__attribute__((warn_unused_result)) static inline uint32_t placesim_less_ppm(uint32_t whole_ppm, uint64_t taken_ppm) {
    return core_left_u32(whole_ppm, taken_ppm);
}

__attribute__((warn_unused_result)) static inline uint32_t placesim_run_of(const demand *truth) {
    return truth->run_ms == 0 ? 1 : truth->run_ms;
}

void placesim_share_out(placesim *sim, uint32_t machine);
void placesim_pace_job(placesim *sim, uint32_t machine, uint32_t job);
__attribute__((warn_unused_result)) uint64_t placesim_free_link(const placesim *sim, uint32_t machine);
void placesim_files_begin(placesim *sim, uint32_t machine, uint32_t job);
void placesim_files_arrive(placesim *sim, uint32_t machine);
void placesim_files_after_resume(placesim *sim, uint32_t machine, uint32_t job);
void placesim_files_after_pause(placesim *sim, uint32_t machine, uint32_t job);
void placesim_files_end(placesim *sim, uint32_t machine, uint32_t job);
void placesim_files_make_room(placesim *sim, uint32_t machine);
__attribute__((warn_unused_result)) uint64_t placesim_files_ms(const placesim *sim, uint32_t machine, uint32_t job);
__attribute__((warn_unused_result)) uint64_t placesim_files_missing(const placesim *sim, uint32_t machine, uint32_t job);
__attribute__((warn_unused_result)) bool placesim_moving_holds(const placesim_plan *plan);
__attribute__((warn_unused_result)) bool placesim_sessions_holds(const placesim_plan *plan);
void placesim_sessions_start(placesim *sim);
__attribute__((warn_unused_result)) bool placesim_sessions_is_session(const placesim *sim, uint32_t job);
__attribute__((warn_unused_result)) bool placesim_sessions_enter(placesim *sim, uint32_t job, demand *expected, placerule_job *place);
void placesim_sessions_job_entered(placesim *sim, uint32_t job);
void placesim_sessions_job_never_fits(placesim *sim, uint32_t job);
__attribute__((warn_unused_result)) bool placesim_sessions_parent_ready(const placesim *sim, uint32_t job);
__attribute__((warn_unused_result)) bool placesim_sessions_is_urgent_build(const placesim *sim, uint32_t job);
__attribute__((warn_unused_result)) bool placesim_account_has_room(placesim *sim, uint32_t job, uint32_t speed_milli);
void placesim_accounts_count(placesim *sim);
__attribute__((warn_unused_result)) uint64_t placesim_account_wait_ms(const placesim_account_state *acct, const accountroom_question *question,
                                                                      bool run_shrinks);
void placesim_account_charge(placesim *sim, uint32_t job);
void placesim_sessions_note_full(placesim *sim, placesim_dimension dimension);
void placesim_sessions_note_reason(placesim *sim, placerule_reason reason);
void placesim_sessions_begin(placesim *sim, uint32_t machine, uint32_t job);
void placesim_sessions_update_bursts(placesim *sim, uint32_t machine);
__attribute__((warn_unused_result)) bool placesim_sessions_peak_passes(const placesim *sim, uint32_t job);
void placesim_sessions_fire_peaks(placesim *sim, uint32_t machine);
void placesim_sessions_end(placesim *sim, uint32_t job);
__attribute__((warn_unused_result)) bool placesim_sessions_waits_for_builds(const placesim *sim, uint32_t job);
__attribute__((warn_unused_result)) uint64_t placesim_sessions_next_peak_ms(const placesim *sim, uint32_t machine);
__attribute__((warn_unused_result)) uint64_t placesim_accounts_next_ms(placesim *sim, uint64_t until_ms);
__attribute__((warn_unused_result)) uint64_t placesim_sessions_stuck(const placesim *sim);
void placesim_refresh(placesim *sim, uint32_t machine);
void placesim_pause_job(placesim *sim, uint32_t job);
void placesim_resume_job(placesim *sim, uint32_t job);
void placesim_begin(placesim *sim, uint32_t machine, const placerule_job *job);
void placesim_end_due(placesim *sim, uint32_t machine);
void placesim_release_due(placesim *sim, uint32_t machine);
void placesim_enter(placesim *sim, uint32_t job);
void placesim_place(placesim *sim);
void placesim_finish(placesim *sim, placesim_result *result);

#endif
