#include <string.h>

#include "systems/posting/editorial/posting_alerts/src/posting_alerts_internal.h"

_Static_assert(POSTING_ALERT_REASON_STAFF_NO_KEY == CHANNELS_NOTICE_WHY_NO_KEY, "the words know the missing key by its number");

static const uint8_t STAFF_BOT[EDITORIAL_ID_BYTES] = {POSTING_ALERT_STAFF_BOT};

void posting_alerts_list_on_notice_ended(posting_alerts_state *state, const ev_head *head, const channels_notice_ended *event) {
    posting_alert_raise_req req = {.subject = STAFF_BOT, .time_us = head->time_us, .kind = POSTING_ALERT_STAFF_BOT,
                                   .reason = event->why, .http_status = event->http_status};
    if (head->len != CHANNELS_NOTICE_ENDED_BYTES || event->stopped > 1u || !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    if (event->stopped == 0u) return;
    posting_alerts_raise(state, &req);
    posting_alerts_name_stops(state);
}

void posting_alerts_list_on_notices_set(posting_alerts_state *state, const ev_head *head, const editorial_notices_set *event) {
    if (head->len != EDITORIAL_NOTICES_SET_BYTES || event->enabled > 1u) {
        posting_alerts_note_unapplied(state);
        return;
    }
    posting_alerts_close_subject(state, POSTING_ALERT_STAFF_BOT, STAFF_BOT);
}
