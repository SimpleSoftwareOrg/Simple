#include "systems/posting/editorial/posting_alerts/src/posting_alerts_internal.h"

void posting_alerts_raise_lost(posting_alerts_state *state, const ev_head *head, const editorial_post_stale *event) {
    const posting_plan *plan = posting_plans_lose(&state->plans, event->post_id);
    posting_alert_raise_req req = {.subject = event->post_id, .post_id = event->post_id, .time_us = head->time_us,
                                   .kind = POSTING_ALERT_APPROVAL_LOST, .reason = event->reason};
    if (plan == NULL) return;
    req.due_utc = plan->due_utc;
    req.channel = plan->channel;
    posting_alerts_close_subject(state, POSTING_ALERT_POST_FAILED, event->post_id);
    posting_alerts_raise(state, &req);
}

void posting_alerts_raise_failed(posting_alerts_state *state, const ev_head *head, const editorial_pub_failed *event) {
    const posting_plan *plan = posting_plans_out(&state->plans, event->pub_id);
    posting_alert_raise_req req = {.time_us = head->time_us, .kind = POSTING_ALERT_POST_FAILED, .channel = event->channel};
    if (plan == NULL || event->actor == EDITORIAL_PUB_ACTOR_PERSON) return;
    if (posting_alerts_missed_of(state, plan->post_id) != NULL) return;
    req.subject = plan->post_id;
    req.post_id = plan->post_id;
    req.due_utc = plan->due_utc;
    posting_alerts_raise(state, &req);
}
