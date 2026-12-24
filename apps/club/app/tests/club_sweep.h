#ifndef APPS_CLUB_APP_TESTS_CLUB_SWEEP_H
#define APPS_CLUB_APP_TESTS_CLUB_SWEEP_H

#include <stdbool.h>

#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"

enum { CLUB_SWEEP_FRESH_CASES = 97, CLUB_SWEEP_RESTART_CASES = 13, CLUB_SWEEP_LEAST_POINTS = 25 };

extern const club_sim_range club_sweep_fresh[CLUB_SWEEP_FRESH_CASES];
extern const club_sim_range club_sweep_restart[CLUB_SWEEP_RESTART_CASES];

void club_sweep(ctest_t *test, bool restart, club_sim_range range);

#endif
