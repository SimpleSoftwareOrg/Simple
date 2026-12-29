#ifndef LIB_FMT_BOXARGS_SRC_BOXARGS_CHECK_H
#define LIB_FMT_BOXARGS_SRC_BOXARGS_CHECK_H

#include <stdint.h>

#include "lib/fmt/boxargs/boxargs.h"

typedef struct boxargs_order {
    uint32_t mounts[BOXARGS_MOUNTS];
    uint32_t pairs[BOXARGS_PAIRS];
} boxargs_order;

__attribute__((warn_unused_result)) boxargs_refusal boxargs_check(const boxargs *box, boxargs_order *order);

#endif
