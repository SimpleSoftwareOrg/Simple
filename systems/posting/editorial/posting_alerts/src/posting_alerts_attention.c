#include <string.h>

#include "systems/posting/editorial/posting_alerts/src/posting_alerts_internal.h"

_Static_assert(POSTING_ALERT_REASON_DELETE_REFUSED == EDITORIAL_FOLLOW_ALERT_FAILED,
               "the words know a refused deletion by the reason of the follow-up");

static bool is_planned_send(const posting_plan *plan, const editorial_pub_attention *event) {
    return memcmp(plan->pub_id, event->pub_id, EDITORIAL_ID_BYTES) == 0;
}

static int64_t start_online(const posting_alerts_state *state, const editorial_pub_attention *event) {
    const posting_alert_record *open = posting_alerts_record_of(state, POSTING_ALERT_PUB_ATTENTION, event->pub_id);
    const posting_plan *plan = posting_plans_of(&state->plans, event->post_id);
    if (open != NULL && open->due_utc != 0) return open->due_utc;
    if (plan == NULL) return 0;
    return is_planned_send(plan, event) && plan->approved_start_utc != 0 ? plan->approved_start_utc : plan->start_utc;
}

static void note_text_online(posting_alerts_state *state, const editorial_pub_attention *event) {
    const posting_plan *plan = posting_plans_of(&state->plans, event->post_id);
    const posting_alert_link *sent = posting_alerts_link_find(state, POSTING_ALERT_LINK_PUB, event->pub_id);
    if (plan == NULL || is_planned_send(plan, event)) return;
    if (posting_alerts_record_of(state, POSTING_ALERT_PUB_ATTENTION, event->pub_id) != NULL) return;
    if (sent == NULL) posting_plans_note_online(&state->plans, event->post_id);
    else posting_plans_note_sent(&state->plans, event->post_id, sent->sent_from);
}

static uint8_t attention_reason(uint8_t reason) {
    static const uint8_t reasons[] = {0, POSTING_ALERT_REASON_EVENT, POSTING_ALERT_REASON_EVENT_REMOVED,
                                      POSTING_ALERT_REASON_EVENT_CANCELLED, POSTING_ALERT_REASON_EVENT_HIDDEN,
                                      POSTING_ALERT_REASON_ADDRESS};
    return reasons[reason];
}

void posting_alerts_list_on_pub_attention(posting_alerts_state *state, const ev_head *head,
                                                    const editorial_pub_attention *event) {
    posting_alert_raise_req req = {.subject = event->pub_id, .post_id = event->post_id, .time_us = head->time_us,
                                   .kind = POSTING_ALERT_PUB_ATTENTION, .channel = event->channel,
                                   .reason = event->reason};
    if (head->len != EDITORIAL_PUB_ATTENTION_BYTES || posting_alerts_zero(event->pub_id, EDITORIAL_ID_BYTES) ||
        posting_alerts_zero(event->post_id, EDITORIAL_ID_BYTES) || event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX ||
        event->reason < EDITORIAL_ATTENTION_EVENT_CHANGED || event->reason > EDITORIAL_ATTENTION_ADDRESS_CHANGED ||
        !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    req.reason = attention_reason(event->reason);
    req.due_utc = start_online(state, event);
    note_text_online(state, event);
    posting_alerts_raise(state, &req);
}

static uint8_t reason_of_follow(uint8_t reason) {
    if (reason == EDITORIAL_FOLLOW_ALERT_CHANGE_REFUSED) return POSTING_ALERT_REASON_CHANGE_REFUSED;
    if (reason == EDITORIAL_FOLLOW_ALERT_PLACE_MOVED) return POSTING_ALERT_REASON_PLACE_MOVED;
    if (reason == EDITORIAL_FOLLOW_ALERT_POSSIBLE) return POSTING_ALERT_REASON_POSSIBLE;
    return reason == EDITORIAL_FOLLOW_ALERT_CANNOT_DELETE ? POSTING_ALERT_REASON_CANNOT_DELETE : reason;
}

void posting_alerts_list_on_follow_alert(posting_alerts_state *state, const ev_head *head,
                                         const editorial_pub_follow_alert *event) {
    posting_alert_raise_req req = {.subject = event->pub_id, .post_id = event->post_id, .time_us = head->time_us,
                                   .kind = POSTING_ALERT_PUB_ATTENTION, .channel = event->channel,
                                   .reason = event->reason};
    if (head->len != EDITORIAL_PUB_FOLLOW_ALERT_BYTES || posting_alerts_zero(event->pub_id, EDITORIAL_ID_BYTES) ||
        posting_alerts_zero(event->post_id, EDITORIAL_ID_BYTES) || event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX ||
        event->reason < EDITORIAL_FOLLOW_ALERT_CHANGED || event->reason > EDITORIAL_FOLLOW_ALERT_MAX ||
        !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    req.reason = reason_of_follow(event->reason);
    posting_alerts_raise(state, &req);
}

static void settle_lost_plan(posting_alerts_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    if (posting_plans_lost(&state->plans, post_id) == NULL) return;
    posting_plans_ended(&state->plans, post_id);
    posting_alerts_close_subject(state, POSTING_ALERT_APPROVAL_LOST, post_id);
}

static bool is_match_open(const posting_alerts_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const posting_alert_record *open = posting_alerts_record_of(state, POSTING_ALERT_PUB_ATTENTION, pub_id);
    return open != NULL && open->reason == POSTING_ALERT_REASON_POSSIBLE;
}

static void settle_replaced(posting_alerts_state *state, const editorial_pub_follow_closed *event) {
    posting_alerts_close_subject(state, POSTING_ALERT_POST_GONE, event->pub_id);
    settle_lost_plan(state, event->post_id);
}

static void close_question(posting_alerts_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const posting_alert_record *open = posting_alerts_record_of(state, POSTING_ALERT_PUB_ATTENTION, pub_id);
    if (open == NULL || open->reason != POSTING_ALERT_REASON_EVENT) return;
    posting_alerts_close_subject(state, POSTING_ALERT_PUB_ATTENTION, pub_id);
}

static bool closed_is_valid(const editorial_pub_follow_closed *event) {
    if (posting_alerts_zero(event->pub_id, EDITORIAL_ID_BYTES) || posting_alerts_zero(event->post_id, EDITORIAL_ID_BYTES)) return false;
    if (event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX) return false;
    if (event->reason < EDITORIAL_FOLLOW_CLOSED_SUPERSEDED || event->reason > EDITORIAL_FOLLOW_CLOSED_MAX) return false;
    return posting_alerts_zero(event->reserved, sizeof event->reserved);
}

static void settle_closed(posting_alerts_state *state, const ev_head *head, const editorial_pub_follow_closed *event) {
    if (event->reason == EDITORIAL_FOLLOW_CLOSED_SUPERSEDED) settle_replaced(state, event);
    else if (!is_match_open(state, event->pub_id)) posting_alerts_raise_gone(state, head, event->pub_id);
}

void posting_alerts_list_on_follow_closed(posting_alerts_state *state, const ev_head *head,
                                          const editorial_pub_follow_closed *event) {
    if (head->len != EDITORIAL_PUB_FOLLOW_CLOSED_BYTES || !closed_is_valid(event)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    if (event->reason == EDITORIAL_FOLLOW_CLOSED_TEXT_FITS) {
        close_question(state, event->pub_id);
        return;
    }
    settle_closed(state, head, event);
    if (event->reason == EDITORIAL_FOLLOW_CLOSED_NOT_THIS) posting_plans_let_go(&state->plans, event->pub_id);
    posting_alerts_close_subject(state, POSTING_ALERT_PUB_ATTENTION, event->pub_id);
    posting_alerts_close_subject(state, POSTING_ALERT_UNKNOWN_GAVE_UP, event->pub_id);
    posting_alerts_close_subject(state, POSTING_ALERT_PUB_WAIT, event->pub_id);
}
