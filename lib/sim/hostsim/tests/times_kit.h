#ifndef LIB_SIM_HOSTSIM_TESTS_TIMES_KIT_H
#define LIB_SIM_HOSTSIM_TESTS_TIMES_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/hostsim/hostsim.h"

extern int64_t times_kit_micros_a_look;

__attribute__((warn_unused_result)) bool times_kit_ready(hostsim *sim);
__attribute__((warn_unused_result)) bool times_kit_unreadable(const char *name);
__attribute__((warn_unused_result)) bool times_kit_end(void);

#endif
