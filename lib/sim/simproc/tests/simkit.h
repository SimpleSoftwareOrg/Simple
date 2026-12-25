#ifndef LIB_SIM_SIMPROC_TESTS_SIMKIT_H
#define LIB_SIM_SIMPROC_TESTS_SIMKIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/io/posix_proc/posix_proc.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simproc/simproc.h"

enum { SIMKIT_START_MS = 5000, SIMKIT_STEP_MS = 10, SIMKIT_OUT_BYTES = 131072, SIMKIT_CWD_FD = 3 };

typedef struct simkit {
    simclock_t clock;
    simproc world;
    pproc_t proc;
    pproc_exit_t exit_info;
    uint64_t out_len;
    uint64_t err_len;
    uint32_t reads;
    bool ended;
    bool out_done;
    bool err_done;
    unsigned char out[SIMKIT_OUT_BYTES];
    unsigned char err[SIMKIT_OUT_BYTES];
} simkit;

bool simkit_init(simkit *kit, uint64_t seed);
pproc_rc_t simkit_start(simkit *kit, const char *path);
pproc_rc_t simkit_start_with(simkit *kit, const char *path, pproc_limits_t limits);
pproc_rc_t simkit_start_input(simkit *kit, const char *path);
void simkit_drain(simkit *kit);
bool simkit_run(simkit *kit, uint64_t most_ms);
uint64_t simkit_now(simkit *kit);
void simkit_advance(simkit *kit, uint64_t millis);

#endif
