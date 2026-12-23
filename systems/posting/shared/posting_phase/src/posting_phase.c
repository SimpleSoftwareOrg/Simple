#include "systems/posting/shared/posting_phase/posting_phase.h"

bool posting_phase_never_starts(const uint8_t event_id[POSTING_APPROVAL_ID_BYTES]) {
    return posting_approval_has_no_event(event_id);
}

int64_t posting_phase_start_of(const uint8_t event_id[POSTING_APPROVAL_ID_BYTES], int64_t start_utc) {
    return posting_phase_never_starts(event_id) ? 0 : start_utc;
}

uint8_t posting_phase_of(int64_t start_utc, int64_t end_utc, int64_t now_utc) {
    if (start_utc <= 0 || now_utc < start_utc) return POSTING_PHASE_AHEAD;
    if (end_utc > start_utc) return now_utc < end_utc ? POSTING_PHASE_BEGUN : POSTING_PHASE_OVER;
    return now_utc - start_utc < POSTING_PHASE_UNKNOWN_END_S ? POSTING_PHASE_BEGUN : POSTING_PHASE_OVER;
}
