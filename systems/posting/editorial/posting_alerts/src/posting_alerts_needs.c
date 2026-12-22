#include "systems/posting/editorial/posting_alerts/posting_alerts.h"

static bool need_after(const posting_alert_record *record, const posting_alerts_need_cursor *cursor) {
    if (cursor->active == 0) return true;
    if (record->first_us != cursor->first_us) return record->first_us > cursor->first_us;
    if (record->site_id != cursor->site_id) return record->site_id > cursor->site_id;
    return record->reason > cursor->reason;
}

static bool need_before(const posting_alert_record *record, const posting_alert_record *best) {
    if (best == NULL) return true;
    if (record->first_us != best->first_us) return record->first_us < best->first_us;
    if (record->site_id != best->site_id) return record->site_id < best->site_id;
    return record->reason < best->reason;
}

const posting_alert_record *posting_alerts_next_need(const posting_alerts_state *state,
                                                     const posting_alerts_need_cursor *cursor,
                                                     posting_alerts_need_cursor *next) {
    const posting_alert_record *best = NULL;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &state->records[slot];
        if (record->active == 0 || record->kind != POSTING_ALERT_DESK_STOPPED) continue;
        if (!need_after(record, cursor)) continue;
        if (need_before(record, best)) best = record;
    }
    if (best == NULL) {
        next->active = 0;
        return NULL;
    }
    next->first_us = best->first_us;
    next->site_id = best->site_id;
    next->reason = best->reason;
    next->active = 1u;
    return best;
}

size_t posting_alerts_needs(const posting_alerts_state *state) {
    size_t total = 0;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &state->records[slot];
        if (record->active != 0 && record->kind == POSTING_ALERT_DESK_STOPPED) total += 1u;
    }
    return total;
}
