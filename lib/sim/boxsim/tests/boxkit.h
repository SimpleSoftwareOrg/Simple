#ifndef LIB_SIM_BOXSIM_TESTS_BOXKIT_H
#define LIB_SIM_BOXSIM_TESTS_BOXKIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/boxsim/boxsim.h"

enum { BOXKIT_SEEN = 256, BOXKIT_ROOMY = 1000, BOXKIT_NEAR_MS = 2 };

typedef struct boxkit_seen {
    uint64_t at_ms;
    uint64_t name;
    uint64_t started;
    boxsim_end end;
} boxkit_seen;

typedef struct boxkit {
    boxsim boxes;
    boxkit_seen seen[BOXKIT_SEEN];
    uint32_t seen_count;
    uint64_t refuse;
    uint64_t crash_at_start;
    uint64_t crash_at_end;
    boxsim_state state_at_start;
} boxkit;

extern const boxsim_limits BOXKIT_LIMITS;

__attribute__((warn_unused_result)) bool boxkit_open(boxkit *kit, const machinesim_profile *profile);
__attribute__((warn_unused_result)) boxsim_rc boxkit_start(boxkit *kit, uint64_t name, const boxsim_script *script);
void boxkit_run_to(boxkit *kit, uint64_t end_ms);
__attribute__((warn_unused_result)) const boxkit_seen *boxkit_end_of(const boxkit *kit, uint64_t name);
__attribute__((warn_unused_result)) bool boxkit_ended(const boxkit *kit, uint64_t name, boxsim_cause cause, uint64_t at_ms);
__attribute__((warn_unused_result)) uint32_t boxkit_count(const boxkit *kit, uint64_t started);

#endif
