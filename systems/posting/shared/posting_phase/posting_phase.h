#ifndef SYSTEMS_POSTING_SHARED_POSTING_PHASE_POSTING_PHASE_H
#define SYSTEMS_POSTING_SHARED_POSTING_PHASE_POSTING_PHASE_H

#include <stdint.h>

enum { POSTING_PHASE_UNKNOWN_END_S = 86400 };

typedef enum posting_phase {
    POSTING_PHASE_AHEAD = 0,
    POSTING_PHASE_BEGUN = 1,
    POSTING_PHASE_OVER = 2
} posting_phase;

uint8_t posting_phase_of(int64_t start_utc, int64_t end_utc, int64_t now_utc);

#endif
