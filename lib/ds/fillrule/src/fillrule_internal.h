#ifndef LIB_DS_FILLRULE_SRC_FILLRULE_INTERNAL_H
#define LIB_DS_FILLRULE_SRC_FILLRULE_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/fillrule/fillrule.h"

typedef struct fillrule_pace {
    uint64_t loss_per_s;
    bool known;
} fillrule_pace;

__attribute__((warn_unused_result)) fillrule_pace fillrule_pace_of(const fillrule *disk, uint64_t window_s);

#endif
