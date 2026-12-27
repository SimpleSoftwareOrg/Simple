#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"

void posting_facts_messages_on_summary(void *raw_state, const ev_head *head, const mail_waiting_for_posting *event) {
    posting_facts_state *state = raw_state;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (event->waiting_count > MAIL_WAITING_MESSAGES_MAX) return;
    if (event->replies_pending_count > MAIL_WAITING_REPLIES_MAX) return;
    state->summary = *event;
}
