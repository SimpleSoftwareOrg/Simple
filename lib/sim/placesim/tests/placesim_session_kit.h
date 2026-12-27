#ifndef LIB_SIM_PLACESIM_TESTS_PLACESIM_SESSION_KIT_H
#define LIB_SIM_PLACESIM_TESTS_PLACESIM_SESSION_KIT_H

#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/sim/placesim/tests/placesim_kit.h"

enum { SESSION_KIT_JOBS = 16, SESSION_KIT_HOUR_MS = 3600000 };

typedef struct session_kit_spec {
    uint32_t index;
    uint64_t asked_ms;
    uint32_t run_ms;
    uint32_t memory_kib;
    uint32_t account;
} session_kit_spec;

placesim_plan *placesim_session_kit_begin(uint32_t memory_kib);
accountroom_window *placesim_session_kit_account(uint32_t left_ppm, uint64_t hour_ppm);
placesim_session_job *placesim_session_kit_job(session_kit_spec spec);
void placesim_session_kit_session(session_kit_spec spec);
void placesim_session_kit_build(uint32_t parent, session_kit_spec spec);
const placesim *placesim_session_kit_run(ctest_t *test);
void placesim_session_kit_ended(ctest_t *test, uint32_t job, uint64_t expected_ms);

#endif
