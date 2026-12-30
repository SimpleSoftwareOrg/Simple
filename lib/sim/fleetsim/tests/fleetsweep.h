#ifndef LIB_SIM_FLEETSIM_TESTS_FLEETSWEEP_H
#define LIB_SIM_FLEETSIM_TESTS_FLEETSWEEP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/nodework/catalog/nodework_catalog.h"
#include "lib/sim/fleetsim/fleetsim.h"

enum { FLEETSWEEP_HOSTS = 6, FLEETSWEEP_JOBS = 40, FLEETSWEEP_TEXT_BYTES = 8192 };

typedef enum {
    FLEETSWEEP_RUNS = 0,
    FLEETSWEEP_ONE_START,
    FLEETSWEEP_ONE_LIFE,
    FLEETSWEEP_KEPT_END,
    FLEETSWEEP_ONE_RESULT,
    FLEETSWEEP_NO_WAIT,
    FLEETSWEEP_ROOM,
    FLEETSWEEP_SAME,
    FLEETSWEEP_CHECKS
} fleetsweep_check;

typedef enum {
    FLEETSWEEP_NO_PLANT = 0,
    FLEETSWEEP_EARLY_START,
    FLEETSWEEP_CLOSED_LOST,
    FLEETSWEEP_FORGED_FORGET,
    FLEETSWEEP_LOG_CUT,
    FLEETSWEEP_NO_LARGE,
    FLEETSWEEP_DOUBLE_MEMORY,
    FLEETSWEEP_EXTRA_DRAW,
    FLEETSWEEP_EARLY_GONE,
    FLEETSWEEP_END_LOST,
    FLEETSWEEP_PLANTS
} fleetsweep_plant;

typedef struct fleetsweep_job {
    boxsim_script script;
    nodework_demand demand;
    uint32_t at_ms;
    uint32_t wall_limit_ms;
    uint8_t work_class;
} fleetsweep_job;

typedef struct fleetsweep_plan {
    uint64_t seed;
    machinesim_profile profiles[FLEETSWEEP_HOSTS];
    fleetsweep_job jobs[FLEETSWEEP_JOBS];
    fleetsim_fault faults[FLEETSIM_FAULTS];
    uint32_t hosts;
    uint32_t job_count;
    uint32_t fault_count;
} fleetsweep_plan;

typedef struct fleetsweep_find {
    uint64_t world_ms;
    uint64_t number;
} fleetsweep_find;

typedef struct fleetsweep_result {
    uint64_t trace;
    uint64_t world_ms;
    uint64_t longest_wait_ms;
    uint32_t broken;
    uint32_t begun;
    uint32_t dropped;
    uint32_t faulted[FLEETSIM_FAULT_KINDS];
    fleetsweep_find finds[FLEETSWEEP_CHECKS];
} fleetsweep_result;

void fleetsweep_plan_make(fleetsweep_plan *plan, uint64_t seed);
__attribute__((warn_unused_result)) uint64_t fleetsweep_plan_quiet_ms(const fleetsweep_plan *plan);
void fleetsweep_run(const fleetsweep_plan *plan, fleetsweep_plant plant, fleetsweep_result *result);
__attribute__((warn_unused_result)) bool fleetsweep_found(const fleetsweep_result *result, fleetsweep_check check);
__attribute__((warn_unused_result)) uint32_t fleetsweep_say(char text[FLEETSWEEP_TEXT_BYTES], const fleetsweep_plan *plan, const fleetsweep_result *result);

#endif
