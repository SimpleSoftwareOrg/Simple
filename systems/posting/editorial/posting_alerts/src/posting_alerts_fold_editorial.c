#include <string.h>

#include "systems/posting/editorial/posting_alerts/src/posting_alerts_internal.h"

static bool fixed_len(const ev_head *head, uint32_t fixed) {
    return head->len == fixed;
}

static bool tail_len(const ev_head *head, uint32_t fixed, uint32_t tail_max) {
    return head->len >= fixed && head->len <= fixed + tail_max;
}

static bool nonzero_id(const uint8_t *value) {
    return !posting_alerts_zero(value, EDITORIAL_ID_BYTES);
}

void posting_alerts_list_on_post_drafted(posting_alerts_state *state, const ev_head *head,
                                                   const editorial_post_drafted *event) {
    posting_alert_raise_req req = {.subject = event->post_id, .post_id = event->post_id, .time_us = head->time_us,
                                   .kind = POSTING_ALERT_DRAFT_WAIT, .channel = event->channel};
    if (!tail_len(head, EDITORIAL_POST_DRAFTED_BYTES, EDITORIAL_TEXT_MAX) || !nonzero_id(event->post_id) ||
        event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX ||
        !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    posting_plans_drafted(&state->plans, event);
    if (posting_plans_lost(&state->plans, event->post_id) != NULL) return;
    if (posting_alerts_failed_of(state, event->post_id) == NULL) posting_alerts_raise(state, &req);
}

void posting_alerts_list_on_post_stale(posting_alerts_state *state, const ev_head *head,
                                                 const editorial_post_stale *event) {
    if (!fixed_len(head, EDITORIAL_POST_STALE_BYTES) || !nonzero_id(event->post_id) ||
        !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    posting_alerts_close_subject(state, POSTING_ALERT_DRAFT_WAIT, event->post_id);
    posting_alerts_close_subject(state, POSTING_ALERT_POST_MISSED, event->post_id);
    posting_alerts_raise_lost(state, head, event);
}

void posting_alerts_list_on_post_approved(posting_alerts_state *state, const ev_head *head,
                                                    const editorial_post_approved *event) {
    if (!fixed_len(head, EDITORIAL_POST_APPROVED_BYTES) || !nonzero_id(event->post_id)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    posting_alerts_close_subject(state, POSTING_ALERT_DRAFT_WAIT, event->post_id);
}

void posting_alerts_list_on_post_rejected(posting_alerts_state *state, const ev_head *head,
                                                    const editorial_post_rejected *event) {
    if (!tail_len(head, EDITORIAL_POST_REJECTED_BYTES, EDITORIAL_NOTE_MAX) || !nonzero_id(event->post_id) ||
        !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    posting_alerts_close_subject(state, POSTING_ALERT_DRAFT_WAIT, event->post_id);
    posting_alerts_close_subject(state, POSTING_ALERT_APPROVAL_LOST, event->post_id);
    posting_alerts_close_subject(state, POSTING_ALERT_POST_FAILED, event->post_id);
    posting_plans_ended(&state->plans, event->post_id);
}

void posting_alerts_list_on_post_withdrawn(posting_alerts_state *state, const ev_head *head,
                                                     const editorial_post_withdrawn *event) {
    if (!tail_len(head, EDITORIAL_POST_WITHDRAWN_BYTES, EDITORIAL_NOTE_MAX) || !nonzero_id(event->post_id) ||
        !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    posting_alerts_close_subject(state, POSTING_ALERT_DRAFT_WAIT, event->post_id);
    posting_alerts_close_post(state, event->post_id);
    posting_plans_ended(&state->plans, event->post_id);
}

void posting_alerts_list_on_pub_due(posting_alerts_state *state, const ev_head *head,
                                              const editorial_pub_due *event) {
    if (!fixed_len(head, EDITORIAL_PUB_DUE_BYTES) || !nonzero_id(event->pub_id) || !nonzero_id(event->post_id) ||
        event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX) {
        posting_alerts_note_unapplied(state);
        return;
    }
    posting_alerts_link_pub(state, event->pub_id, event->post_id);
    posting_plans_went_out(&state->plans, event->post_id, event->pub_id);
    posting_alerts_close_pub(state, event->pub_id);
    posting_alerts_close_subject(state, POSTING_ALERT_POST_MISSED, event->post_id);
    posting_alerts_close_subject(state, POSTING_ALERT_POST_FAILED, event->post_id);
}

void posting_alerts_list_on_pub_live(posting_alerts_state *state, const ev_head *head,
                                               const editorial_pub_live *event) {
    if (!tail_len(head, EDITORIAL_PUB_LIVE_BYTES, EDITORIAL_LIVE_TAIL_MAX) || !nonzero_id(event->pub_id) ||
        event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX ||
        !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    posting_alerts_close_pub(state, event->pub_id);
    posting_plans_is_live(&state->plans, event->pub_id);
}

void posting_alerts_list_on_pub_failed(posting_alerts_state *state, const ev_head *head,
                                                 const editorial_pub_failed *event) {
    if (!tail_len(head, EDITORIAL_PUB_FAILED_BYTES, EDITORIAL_ERROR_MAX) || !nonzero_id(event->pub_id) ||
        event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX ||
        !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    posting_alerts_close_pub(state, event->pub_id);
    posting_alerts_raise_failed(state, head, event);
}

void posting_alerts_list_on_pub_unknown(posting_alerts_state *state, const ev_head *head,
                                                  const editorial_pub_unknown *event) {
    if (!fixed_len(head, EDITORIAL_PUB_UNKNOWN_BYTES) || !nonzero_id(event->pub_id) ||
        event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX ||
        !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
    }
}

void posting_alerts_list_on_pub_waits(posting_alerts_state *state, const ev_head *head,
                                                const editorial_pub_waits_person *event) {
    const posting_alert_link *link;
    uint8_t post_id[EDITORIAL_ID_BYTES] = {0};
    posting_alert_raise_req req;
    if (!tail_len(head, EDITORIAL_PUB_WAITS_PERSON_BYTES, EDITORIAL_NOTE_MAX) || !nonzero_id(event->pub_id) ||
        event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX ||
        event->reason < EDITORIAL_WAIT_MANUAL || event->reason > EDITORIAL_WAIT_DESK_CONTENT ||
        !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    link = posting_alerts_link_find(state, POSTING_ALERT_LINK_PUB, event->pub_id);
    if (link != NULL) memcpy(post_id, link->post_id, EDITORIAL_ID_BYTES);
    posting_alerts_close_subject(state, POSTING_ALERT_UNKNOWN_GAVE_UP, event->pub_id);
    req = (posting_alert_raise_req){.subject = event->pub_id, .post_id = post_id, .time_us = head->time_us,
                                    .kind = POSTING_ALERT_PUB_WAIT, .channel = event->channel, .reason = event->reason};
    posting_alerts_raise(state, &req);
}

static int64_t start_online(const posting_alerts_state *state, const editorial_pub_attention *event) {
    const posting_alert_record *open = posting_alerts_record_of(state, POSTING_ALERT_PUB_ATTENTION, event->pub_id);
    const posting_plan *plan = posting_plans_of(&state->plans, event->post_id);
    if (open != NULL && open->due_utc != 0) return open->due_utc;
    return plan != NULL ? plan->start_utc : 0;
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
    if (!fixed_len(head, EDITORIAL_PUB_ATTENTION_BYTES) || !nonzero_id(event->pub_id) ||
        !nonzero_id(event->post_id) || event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX ||
        event->reason < EDITORIAL_ATTENTION_EVENT_CHANGED || event->reason > EDITORIAL_ATTENTION_ADDRESS_CHANGED ||
        !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    req.reason = attention_reason(event->reason);
    req.due_utc = start_online(state, event);
    posting_alerts_raise(state, &req);
}

static bool week_batch_released_valid(const ev_head *head, const editorial_week_batch_released *event) {
    if (head->len != sizeof *event) return false;
    if (event->channel == 0u || event->channel > EDITORIAL_CHANNELS_MAX) return false;
    if (event->week_day < 0 || event->week_day > EDITORIAL_RULE_DAY_MAX) return false;
    if (event->total < 1u || event->total > 2048u || event->left_out > event->total) return false;
    return posting_alerts_zero(event->reserved, sizeof event->reserved);
}

void posting_alerts_list_on_week_batch_released(posting_alerts_state *state, const ev_head *head,
                                               const editorial_week_batch_released *event) {
    uint8_t subject[EDITORIAL_ID_BYTES] = {0};
    posting_alert_raise_req req;
    uint32_t day = 0u;
    if (!week_batch_released_valid(head, event)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    if (event->left_out == 0u) return;
    memcpy(&day, &event->week_day, sizeof day);
    memcpy(subject, &day, sizeof day);
    subject[4] = event->channel;
    req = (posting_alert_raise_req){.subject = subject, .post_id = NULL, .time_us = head->time_us,
                                    .week_day = event->week_day, .left_out = event->left_out, .total = event->total,
                                    .kind = POSTING_ALERT_WEEK_BATCH_INCOMPLETE, .channel = event->channel,
                                    .reason = 1u};
    posting_alerts_raise(state, &req);
}

void posting_alerts_list_on_follow_alert(posting_alerts_state *state, const ev_head *head,
                                         const editorial_pub_follow_alert *event) {
    posting_alert_raise_req req = {.subject = event->pub_id, .post_id = event->post_id, .time_us = head->time_us,
                                   .kind = POSTING_ALERT_PUB_ATTENTION, .channel = event->channel,
                                   .reason = event->reason};
    if (!fixed_len(head, EDITORIAL_PUB_FOLLOW_ALERT_BYTES) || !nonzero_id(event->pub_id) ||
        !nonzero_id(event->post_id) || event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX ||
        event->reason < EDITORIAL_FOLLOW_ALERT_CHANGED || event->reason > EDITORIAL_FOLLOW_ALERT_MAX ||
        !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    posting_alerts_raise(state, &req);
}

void posting_alerts_list_on_follow_closed(posting_alerts_state *state, const ev_head *head,
                                          const editorial_pub_follow_closed *event) {
    if (!fixed_len(head, EDITORIAL_PUB_FOLLOW_CLOSED_BYTES) || !nonzero_id(event->pub_id) ||
        !nonzero_id(event->post_id) || event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX ||
        event->reason < EDITORIAL_FOLLOW_CLOSED_SUPERSEDED || event->reason > EDITORIAL_FOLLOW_CLOSED_MAX ||
        !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    posting_alerts_close_subject(state, POSTING_ALERT_PUB_ATTENTION, event->pub_id);
}

void posting_alerts_list_on_channel_set(posting_alerts_state *state, const ev_head *head,
                                                  const editorial_channel_set *event) {
    if (!tail_len(head, EDITORIAL_CHANNEL_SET_BYTES, EDITORIAL_CHANNEL_NAME_MAX) ||
        event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX || event->enabled > 1u ||
        !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
    }
}
