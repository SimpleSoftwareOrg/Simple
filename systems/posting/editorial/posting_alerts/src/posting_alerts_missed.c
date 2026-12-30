#include <string.h>

#include "lib/base/core/units.h"
#include "systems/posting/editorial/posting_alerts/src/posting_alerts_internal.h"
#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"

void posting_alerts_list_on_rt_started(posting_alerts_state *state, const ev_head *head, const ev_started *event) {
    (void)event;
    state->has_started = ev_time_known(head) ? 1u : 0u;
    state->started_us = state->has_started != 0 ? head->time_us : 0;
    state->store_runs = 0u;
    posting_alerts_name_stops(state);
}

void posting_alerts_list_on_missed_limit(posting_alerts_state *state, const ev_head *head,
                                         const editorial_missed_limit_set *event) {
    if (head->len != EDITORIAL_MISSED_LIMIT_SET_BYTES || !posting_missed_limit_valid(event->limit_s) ||
        !posting_alerts_zero(event->reserved, sizeof event->reserved)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    state->missed_limit_s = event->limit_s;
    posting_alerts_name_stops(state);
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

static bool begun_first(const posting_alerts_state *state, const editorial_post_missed *event, int64_t now_utc) {
    const posting_plan *plan = posting_plans_of(&state->plans, event->post_id);
    if (plan == NULL || posting_missed_is_late(event->due_utc, now_utc, state->missed_limit_s)) return false;
    return posting_missed_past_start(event->due_utc, plan->start_utc, now_utc);
}

static uint8_t why_missed(const posting_alerts_state *state, const editorial_post_missed *event, int64_t now_utc) {
    if (begun_first(state, event, now_utc)) return MISSED_WORDS_BEGUN;
    if (!posting_missed_is_late(event->due_utc, now_utc, state->missed_limit_s)) return MISSED_WORDS_BY_HAND;
    int64_t last_utc = posting_missed_last(event->due_utc, state->missed_limit_s);
    uint8_t cause = posting_stops_at(&state->stops, event->channel, last_utc);
    if (cause == POSTING_STOPS_OFF) return MISSED_WORDS_CHANNEL_OFF;
    if (cause == POSTING_STOPS_HALTED) return MISSED_WORDS_CHANNEL_STOPPED;
    if (state->has_started == 0) return MISSED_WORDS_LATE;
    return state->started_us / CORE_MICROS_PER_SECOND > last_utc ? MISSED_WORDS_SERVER_DOWN : MISSED_WORDS_LATE;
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
    req.reason = why_missed(state, event, head->time_us / CORE_MICROS_PER_SECOND);
    posting_alerts_close_subject(state, POSTING_ALERT_POST_FAILED, event->post_id);
    posting_alerts_raise(state, &req);
}
