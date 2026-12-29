#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_RUNNING_ICASH_RUNNING_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_RUNNING_ICASH_RUNNING_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/shared/outside_venue/outside_venue.h"

enum {
    ICASH_RUNNING_LEAD_S = 3600,
    ICASH_RUNNING_TAIL_S = 3600,
    ICASH_RUNNING_SCAN = 16
};

__attribute__((warn_unused_result)) bool icash_running_open(const outside_venue_venue *venue, int64_t now_utc);
__attribute__((warn_unused_result)) int64_t icash_running_next_open(const outside_venue_venue *venue, int64_t now_utc, uint32_t horizon_s);

#endif
