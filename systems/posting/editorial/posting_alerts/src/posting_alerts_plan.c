#include "systems/posting/editorial/posting_alerts/src/posting_alerts_internal.h"

static void raise_plan(posting_alerts_state *state, const ev_head *head, const posting_plan *plan, uint8_t reason) {
    posting_alert_raise_req req = {.subject = plan->post_id, .post_id = plan->post_id, .time_us = head->time_us,
                                   .kind = POSTING_ALERT_APPROVAL_LOST, .channel = plan->channel, .reason = reason,
                                   .due_utc = plan->due_utc};
    posting_alerts_raise(state, &req);
}

void posting_alerts_raise_lost(posting_alerts_state *state, const ev_head *head, const editorial_post_stale *event) {
    const bool is_withheld = event->reason == EDITORIAL_STALE_EVENT_WITHHELD;
    const posting_plan *plan = is_withheld ? posting_plans_stop(&state->plans, event->post_id) : posting_plans_lose(&state->plans, event->post_id);
    if (plan == NULL) return;
    posting_alerts_close_subject(state, POSTING_ALERT_POST_FAILED, event->post_id);
    raise_plan(state, head, plan, event->reason);
}

void posting_alerts_end_stopped(posting_alerts_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posting_plan *plan = posting_plans_lost(&state->plans, post_id);
    if (plan == NULL || plan->due_utc != 0) return;
    posting_plans_ended(&state->plans, post_id);
    posting_alerts_close_subject(state, POSTING_ALERT_APPROVAL_LOST, post_id);
}

void posting_alerts_raise_gone(posting_alerts_state *state, const ev_head *head, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const posting_plan *plan = posting_plans_gone(&state->plans, pub_id);
    if (plan == NULL) return;
    posting_alerts_close_subject(state, POSTING_ALERT_DRAFT_WAIT, plan->post_id);
    raise_plan(state, head, plan, EDITORIAL_STALE_EVENT_CHANGED);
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
