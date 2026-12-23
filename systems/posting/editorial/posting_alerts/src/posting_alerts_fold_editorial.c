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
    posting_alerts_end_stopped(state, event->post_id);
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

static void close_possible(posting_alerts_state *state, const editorial_pub_live *event) {
    const posting_alert_record *open = posting_alerts_record_of(state, POSTING_ALERT_PUB_ATTENTION, event->pub_id);
    if (event->actor == EDITORIAL_PUB_ACTOR_SYSTEM || event->remote_id_bytes == 0) return;
    if (open != NULL && open->reason == POSTING_ALERT_REASON_POSSIBLE) posting_alerts_close_subject(state, POSTING_ALERT_PUB_ATTENTION, event->pub_id);
}

void posting_alerts_list_on_pub_live(posting_alerts_state *state, const ev_head *head,
                                               const editorial_pub_live *event) {
    const posting_plan *plan;
    if (!tail_len(head, EDITORIAL_PUB_LIVE_BYTES, EDITORIAL_LIVE_TAIL_MAX) || !nonzero_id(event->pub_id) ||
        event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX ||
        !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    posting_alerts_close_online(state, event->pub_id);
    close_possible(state, event);
    plan = posting_plans_is_live(&state->plans, event->pub_id);
    if (plan != NULL) posting_alerts_close_subject(state, POSTING_ALERT_APPROVAL_LOST, plan->post_id);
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

static void take_over_lost(posting_alerts_state *state, posting_alert_raise_req *req) {
    const posting_alert_record *lost = posting_alerts_record_of(state, POSTING_ALERT_UNKNOWN_GAVE_UP, req->subject);
    if (lost != NULL) req->total = lost->total;
    posting_alerts_close_subject(state, POSTING_ALERT_UNKNOWN_GAVE_UP, req->subject);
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
    req = (posting_alert_raise_req){.subject = event->pub_id, .post_id = post_id, .time_us = head->time_us,
                                    .kind = POSTING_ALERT_PUB_WAIT, .channel = event->channel, .reason = event->reason};
    take_over_lost(state, &req);
    posting_alerts_raise(state, &req);
}

void posting_alerts_list_on_channel_set(posting_alerts_state *state, const ev_head *head,
                                                  const editorial_channel_set *event) {
    if (!tail_len(head, EDITORIAL_CHANNEL_SET_BYTES, EDITORIAL_CHANNEL_NAME_MAX) ||
        event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX || event->enabled > 1u ||
        !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
    }
}
