#ifndef TOOLS_LAKE_STRAYWORK_STRAYSTAT_H
#define TOOLS_LAKE_STRAYWORK_STRAYSTAT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

static const uint64_t STRAYSTAT_TICKS_MOST = UINT64_C(1) << 53;

typedef struct straystat {
    core_str_t name;
    uint64_t ticks;
    uint64_t start;
    bool ended;
} straystat;

bool straystat_read(core_str_t text, straystat *stat);
bool straystat_peak(core_str_t text, uint64_t *kib);
bool straystat_busy(core_str_t text, uint64_t *ticks);

#endif
