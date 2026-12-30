#ifndef LIB_MOD_ACTS_SRC_ACTS_INNER_H
#define LIB_MOD_ACTS_SRC_ACTS_INNER_H

#include <stdint.h>

#include "lib/mod/acts/acts.h"

__attribute__((warn_unused_result)) const acts_open *acts_first_over(const acts_waiting *waiting, int64_t now_us);
void acts_drop(acts_waiting *waiting, uint64_t act);

#endif
