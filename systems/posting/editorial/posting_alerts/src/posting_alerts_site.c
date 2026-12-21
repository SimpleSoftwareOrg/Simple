#include <string.h>

#include "systems/posting/editorial/posting_alerts/src/posting_alerts_internal.h"

void posting_alerts_desk_subject(uint16_t site_id, uint8_t reason, uint8_t out[EDITORIAL_ID_BYTES]) {
    uint32_t low = (uint32_t)site_id & 0xFFu;
    uint32_t high = ((uint32_t)site_id >> 8) & 0xFFu;
    memset(out, 0, EDITORIAL_ID_BYTES);
    memcpy(&out[0], &low, 1u);
    memcpy(&out[1], &high, 1u);
    memcpy(&out[2], &reason, 1u);
}

uint16_t posting_alerts_site_of(const posting_alerts_state *state, uint8_t channel) {
    uint16_t site_id;
    if (state == NULL || channel == 0 || channel > EDITORIAL_CHANNELS_MAX) return 0;
    site_id = state->site_ids[channel - 1u];
    return site_id != 0 ? site_id : (uint16_t)channel;
}

void posting_alerts_list_on_desk_site_set(posting_alerts_state *state, const ev_head *head,
                                          const assist_desk_site_set *event) {
    (void)head;
    if (state == NULL || event == NULL) return;
    if (event->site_id == 0 || event->channel == 0 || event->channel > ASSIST_CHANNELS_MAX ||
        event->flags > ASSIST_DESK_FLAGS_MAX || !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    state->site_ids[event->channel - 1u] = event->site_id;
}

void posting_alerts_close_site_reason(posting_alerts_state *state, uint16_t site_id, uint8_t reason,
                                      uint32_t person) {
    uint8_t subject[EDITORIAL_ID_BYTES];
    if (state == NULL) return;
    posting_alerts_desk_subject(site_id, reason, subject);
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        posting_alert_record *record = &state->records[slot];
        if (record->active == 0 || record->kind != POSTING_ALERT_DESK_STOPPED) continue;
        if (memcmp(record->subject, subject, EDITORIAL_ID_BYTES) != 0) continue;
        record->active = 0;
        record->person = person;
    }
}

void posting_alerts_list_on_desk_cleared(posting_alerts_state *state, const ev_head *head,
                                         const editorial_desk_cleared *event) {
    (void)head;
    if (state == NULL || event == NULL) return;
    if (event->person == 0 || event->site_id == 0 || event->reason < ASSIST_STOP_PLAYBOOK ||
        event->reason > ASSIST_STOP_IO || event->reserved != 0) {
        posting_alerts_note_unapplied(state);
        return;
    }
    posting_alerts_close_site_reason(state, event->site_id, event->reason, event->person);
}
