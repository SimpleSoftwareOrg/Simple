#ifndef LIB_RT_EVSTEP_TESTS_SHARE_H
#define LIB_RT_EVSTEP_TESTS_SHARE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evstep/tests/fill.h"
#include "lib/rt/evstep/tests/kit.h"

typedef struct share_order {
    bool swell;
    uint8_t count;
    uint8_t tails[GO_TAIL_MAX];
} share_order;

void share_input(lab_kit *kit, const share_order *order);

#endif
