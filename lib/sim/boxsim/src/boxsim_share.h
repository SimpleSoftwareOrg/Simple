#ifndef LIB_SIM_BOXSIM_SRC_BOXSIM_SHARE_H
#define LIB_SIM_BOXSIM_SRC_BOXSIM_SHARE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/boxsim/boxsim.h"

enum { BOXSIM_WORK_UNITS = 1000000 };

void boxsim_share_load(boxsim_box *box);
__attribute__((warn_unused_result)) bool boxsim_share_is_done(const boxsim_box *box);
void boxsim_share_work(boxsim *boxes, uint64_t for_ms);
__attribute__((warn_unused_result)) uint64_t boxsim_share_next_ms(const boxsim *boxes);

#endif
