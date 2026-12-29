#ifndef SYSTEMS_POSTING_SHARED_POSTING_PHASE_POSTING_PHASE_H
#define SYSTEMS_POSTING_SHARED_POSTING_PHASE_POSTING_PHASE_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/shared/posting_approval/posting_approval.h"

enum { POSTING_PHASE_UNKNOWN_END_S = 86400 };

typedef enum posting_phase {
    POSTING_PHASE_AHEAD = 0,
    POSTING_PHASE_BEGUN = 1,
    POSTING_PHASE_OVER = 2
} posting_phase;

__attribute__((warn_unused_result)) bool posting_phase_never_starts(const uint8_t event_id[POSTING_APPROVAL_ID_BYTES]);
__attribute__((warn_unused_result)) int64_t posting_phase_start_of(const uint8_t event_id[POSTING_APPROVAL_ID_BYTES], int64_t start_utc);
__attribute__((warn_unused_result)) uint8_t posting_phase_of(int64_t start_utc, int64_t end_utc, int64_t now_utc);

#endif
