#include <string.h>

#include "systems/posting/editorial/posting_alerts/src/posting_alerts_internal.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"

void posting_alerts_list_on_rt_started(posting_alerts_state *state, const ev_head *head, const ev_started *event) {
    (void)event;
    state->has_started = ev_time_known(head) ? 1u : 0u;
    state->started_us = state->has_started != 0 ? head->time_us : 0;
}

void posting_alerts_list_on_missed_limit(posting_alerts_state *state, const ev_head *head,
                                         const editorial_missed_limit_set *event) {
    if (head->len != EDITORIAL_MISSED_LIMIT_SET_BYTES || !posting_missed_limit_valid(event->limit_s) ||
        !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    state->missed_limit_s = event->limit_s;
}

void posting_alerts_list_on_post_scheduled(posting_alerts_state *state, const ev_head *head,
                                           const editorial_post_scheduled *event) {
    if (head->len != EDITORIAL_POST_SCHEDULED_BYTES || posting_alerts_zero(event->post_id, EDITORIAL_ID_BYTES) ||
        !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    posting_alerts_close_subject(state, POSTING_ALERT_POST_MISSED, event->post_id);
    posting_alerts_close_subject(state, POSTING_ALERT_APPROVAL_LOST, event->post_id);
    posting_alerts_close_subject(state, POSTING_ALERT_POST_FAILED, event->post_id);
    posting_plans_scheduled(&state->plans, event);
}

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

static uint8_t why_missed(const posting_alerts_state *state, int64_t due_utc) {
    bool down = state->has_started != 0 &&
                posting_missed_is_late(due_utc, state->started_us / 1000000, state->missed_limit_s);
    return down ? POSTING_ALERT_MISSED_SERVER_DOWN : POSTING_ALERT_MISSED_LATE;
}

void posting_alerts_list_on_post_missed(posting_alerts_state *state, const ev_head *head,
                                        const editorial_post_missed *event) {
    posting_alert_raise_req req = {.subject = event->post_id, .post_id = event->post_id, .time_us = head->time_us,
                                   .due_utc = event->due_utc, .limit_s = posting_missed_limit(state->missed_limit_s),
                                   .kind = POSTING_ALERT_POST_MISSED, .channel = event->channel};
    if (head->len != EDITORIAL_POST_MISSED_BYTES || posting_alerts_zero(event->post_id, EDITORIAL_ID_BYTES) ||
        event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX ||
        !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    req.reason = why_missed(state, event->due_utc);
    posting_alerts_close_subject(state, POSTING_ALERT_POST_FAILED, event->post_id);
    posting_alerts_raise(state, &req);
}

static const posting_alert_record *open_of_post(const posting_alerts_state *state, uint8_t kind,
                                                const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &state->records[slot];
        if (record->active == 0 || record->kind != kind) continue;
        if (memcmp(record->post_id, post_id, EDITORIAL_ID_BYTES) == 0) return record;
    }
    return NULL;
}

const posting_alert_record *posting_alerts_missed_of(const posting_alerts_state *state,
                                                     const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return open_of_post(state, POSTING_ALERT_POST_MISSED, post_id);
}

const posting_alert_record *posting_alerts_lost_of(const posting_alerts_state *state,
                                                   const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return open_of_post(state, POSTING_ALERT_APPROVAL_LOST, post_id);
}

const posting_alert_record *posting_alerts_failed_of(const posting_alerts_state *state,
                                                     const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return open_of_post(state, POSTING_ALERT_POST_FAILED, post_id);
}

static uint32_t channel_bit(uint8_t channel) {
    return channel == 0 || channel > EDITORIAL_CHANNELS_MAX ? 0u : 1u << (channel - 1u);
}

void posting_alerts_note_switch(posting_alerts_state *state, const channels_switch_set *event) {
    uint32_t bits = state->switched_on;
    if (event->enabled == 1u) bits |= channel_bit(event->channel);
    else bits &= ~channel_bit(event->channel);
    memcpy(&state->switched_on, &bits, sizeof state->switched_on);
}

bool posting_alerts_switched_off(const posting_alerts_state *state, uint8_t channel) {
    return (state->switched_on & channel_bit(channel)) == 0;
}
