#include "systems/posting/editorial/posting_alerts/src/posting_alerts_internal.h"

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
