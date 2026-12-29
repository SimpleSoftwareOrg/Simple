#ifndef LIB_SIM_PLACESIM_TESTS_PLACESIM_KIT_H
#define LIB_SIM_PLACESIM_TESTS_PLACESIM_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/placesim/placesim.h"

enum { KIT_JOBS = 128, KIT_MEMORY = 1000, KIT_SPACE = 500 };

typedef struct kit_news {
    uint64_t ended_ms[KIT_JOBS];
    uint32_t ends[KIT_JOBS];
    uint32_t stops[KIT_JOBS];
    uint32_t questions[KIT_JOBS];
    uint32_t heard;
    uint32_t heard_when_asked[KIT_JOBS];
    placesim_question last_question;
    bool early;
} kit_news;

__attribute__((warn_unused_result)) placesim_plan *placesim_kit_begin(void);
__attribute__((warn_unused_result)) placesim_plan *placesim_kit_plan(void);
__attribute__((warn_unused_result)) placesim_machine *placesim_kit_machine(uint32_t processor_milli, uint32_t speed_milli);
__attribute__((warn_unused_result)) placesim_job *placesim_kit_job(uint64_t asked_ms, uint32_t run_ms, uint32_t processor_ms);
__attribute__((warn_unused_result)) placesim_rc placesim_kit_run(placesim_result *result);
__attribute__((warn_unused_result)) const kit_news *placesim_kit_heard(void);
__attribute__((warn_unused_result)) demand placesim_kit_expect_100(void *context, const placesim_question *question);

#endif
