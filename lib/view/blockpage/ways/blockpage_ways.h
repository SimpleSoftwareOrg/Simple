#ifndef LIB_VIEW_BLOCKPAGE_WAYS_BLOCKPAGE_WAYS_H
#define LIB_VIEW_BLOCKPAGE_WAYS_BLOCKPAGE_WAYS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"

typedef struct blockpage_ways_foot {
    uint32_t wide;
    uint32_t small_below;
    bool has_earlier;
    bool has_later;
    bool earlier_spoken;
    bool later_spoken;
    uint8_t reserved[4];
} blockpage_ways_foot;

void blockpage_ways_foot_parts(core_buf_t *out, const blockpage_ways_foot *foot);

#endif
