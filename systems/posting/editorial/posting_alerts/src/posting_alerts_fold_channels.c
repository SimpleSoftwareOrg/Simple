#include <string.h>

#include "systems/posting/editorial/posting_alerts/src/posting_alerts_internal.h"
#include "systems/posting/shared/posting_halt/posting_halt.h"
#include "systems/posting/shared/posting_renew/posting_renew.h"

_Static_assert(POSTING_HALT_KEY_REFUSED == CHANNELS_ALERT_AUTH_EXPIRED, "a refused key is the first stop reason");
_Static_assert(POSTING_HALT_NOT_CONFIGURED == CHANNELS_ALERT_NOT_CONFIGURED, "a missing key is the second stop reason");
_Static_assert(POSTING_HALT_REPEATED_FAILURE == CHANNELS_ALERT_REPEATED_FAILURE, "repeated failure is the third stop reason");
_Static_assert(POSTING_ALERT_CHANNEL_UNKNOWN_GAVE_UP == CHANNELS_ALERT_UNKNOWN_GAVE_UP, "the words know the lost answer by its number");
_Static_assert(POSTING_ALERT_CHANNEL_POST_GONE == CHANNELS_ALERT_POST_GONE, "the words know the missing post by its number");
_Static_assert(POSTING_ALERT_CHANNEL_REJECTED_AFTER == CHANNELS_ALERT_REJECTED_AFTER, "the words know the late refusal by its number");
_Static_assert(POSTING_ALERT_CHANNEL_LOOK_FAILED == CHANNELS_ALERT_LOOK_FAILED, "the words know the failed look by its number");
_Static_assert(POSTING_ALERT_CHANNEL_NOT_SEEN == CHANNELS_ALERT_NOT_SEEN, "the words know the unseen post by its number");

static bool nonzero_channel_id(const uint8_t *value) {
    return !posting_alerts_zero(value, CHANNELS_ID_BYTES);
}

static bool switch_set_valid(const channels_switch_set *event) {
    return event->channel >= 1u && event->channel <= CHANNELS_CHANNELS_MAX && event->enabled <= 1u &&
           posting_alerts_zero(event->reserved, sizeof event->reserved);
}

static uint8_t missing_key_reason(const posting_alerts_state *state) {
    uint8_t reason = POSTING_HALT_NOT_CONFIGURED;
    for (uint32_t index = 0; index < POSTING_ALERTS_KEYS; index++) {
        if (state->keys[index].store_held == CHANNELS_STORE_KEY_REFUSED) return POSTING_HALT_NO_RIGHT_TO_KEY;
        if (state->keys[index].store_held > CHANNELS_STORE_KEY_THERE) reason = POSTING_HALT_NOT_IN_STORE;
    }
    return reason;
}

static void raise_channel_halted(posting_alerts_state *state, const ev_head *head, const channels_alert *event) {
    uint8_t subject[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES] = {0};
    const posting_alert_link *link;
    posting_alert_raise_req req;
    posting_alerts_channel_id(event->channel, subject);
    if (nonzero_channel_id(event->pub_id)) {
        link = posting_alerts_link_find(state, POSTING_ALERT_LINK_PUB, event->pub_id);
        if (link != NULL) memcpy(post_id, link->post_id, EDITORIAL_ID_BYTES);
    } else if (posting_alerts_is_open(state, POSTING_ALERT_REFRESH_FAILED, subject)) {
        return;
    }
    req = (posting_alert_raise_req){.subject = subject, .post_id = post_id, .time_us = head->time_us,
                                    .kind = POSTING_ALERT_CHANNEL_HALTED, .channel = event->channel,
                                    .reason = event->reason == CHANNELS_ALERT_NOT_CONFIGURED ? missing_key_reason(state) : event->reason,
                                    .http_status = event->http_status};
    posting_alerts_raise(state, &req);
}

static void raise_look_failed(posting_alerts_state *state, const ev_head *head, const channels_alert *event) {
    uint8_t subject[EDITORIAL_ID_BYTES];
    posting_alert_raise_req req;
    posting_alerts_channel_id(event->channel, subject);
    if (posting_alerts_is_open(state, POSTING_ALERT_REFRESH_FAILED, subject)) return;
    if (posting_alerts_is_open(state, POSTING_ALERT_CHANNEL_HALTED, subject)) return;
    req = (posting_alert_raise_req){.subject = subject, .time_us = head->time_us, .kind = POSTING_ALERT_LOOK_FAILED,
                                    .channel = event->channel, .reason = event->reason, .http_status = event->http_status};
    posting_alerts_raise(state, &req);
}

static void close_look_failed(posting_alerts_state *state, uint8_t channel) {
    uint8_t subject[EDITORIAL_ID_BYTES];
    posting_alerts_channel_id(channel, subject);
    posting_alerts_close_subject(state, POSTING_ALERT_LOOK_FAILED, subject);
}

static void take_over_refused(posting_alerts_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const posting_alert_record *refused = posting_alerts_record_of(state, POSTING_ALERT_PUB_ATTENTION, pub_id);
    if (refused == NULL || refused->reason != POSTING_ALERT_REASON_DELETE_REFUSED) return;
    posting_alerts_close_subject(state, POSTING_ALERT_PUB_ATTENTION, pub_id);
}

static void raise_pub_alert(posting_alerts_state *state, const ev_head *head, const channels_alert *event) {
    uint8_t post_id[EDITORIAL_ID_BYTES] = {0};
    const posting_alert_link *link = posting_alerts_link_find(state, POSTING_ALERT_LINK_PUB, event->pub_id);
    uint8_t kind = POSTING_ALERT_UNKNOWN_GAVE_UP;
    uint16_t looks = 0;
    posting_alert_raise_req req;
    if (event->failure_count <= CHANNELS_CHECKS_MAX) memcpy(&looks, &event->failure_count, sizeof looks);
    if (link != NULL) memcpy(post_id, link->post_id, EDITORIAL_ID_BYTES);
    if (event->reason == CHANNELS_ALERT_UNKNOWN_GAVE_UP) take_over_refused(state, event->pub_id);
    if (event->reason == CHANNELS_ALERT_POST_GONE) kind = POSTING_ALERT_POST_GONE;
    if (event->reason == CHANNELS_ALERT_REJECTED_AFTER) kind = POSTING_ALERT_REJECTED_AFTER;
    if (event->reason == CHANNELS_ALERT_NOT_SEEN) kind = POSTING_ALERT_NOT_SEEN;
    else posting_alerts_close_subject(state, POSTING_ALERT_NOT_SEEN, event->pub_id);
    req = (posting_alert_raise_req){.subject = event->pub_id, .post_id = post_id, .time_us = head->time_us,
                                    .kind = kind, .channel = event->channel, .reason = event->reason, .total = looks};
    posting_alerts_raise(state, &req);
}

void posting_alerts_list_on_switch_set(posting_alerts_state *state, const ev_head *head,
                                                 const channels_switch_set *event) {
    if (head->len != CHANNELS_SWITCH_SET_BYTES || !switch_set_valid(event)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    posting_alerts_note_switch(state, event->channel, event->enabled == 1u);
    posting_stops_switch(&state->stops, event->channel, event->enabled, head->time_us);
    if (event->enabled != 1u) return;
    posting_alerts_close_channel(state, event->channel);
    close_look_failed(state, event->channel);
}

static bool chan_alert_valid(const ev_head *head, const channels_alert *event) {
    if (head->len != CHANNELS_ALERT_BYTES) return false;
    if (event->channel == 0 || event->channel > CHANNELS_CHANNELS_MAX) return false;
    if (event->reason == 0 || event->reason > CHANNELS_ALERT_MAX || event->stopped > 1u) return false;
    return posting_alerts_zero(event->reserved, sizeof event->reserved);
}

void posting_alerts_list_on_chan_alert(posting_alerts_state *state, const ev_head *head,
                                                 const channels_alert *event) {
    if (!chan_alert_valid(head, event)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    if (event->reason <= CHANNELS_ALERT_REPEATED_FAILURE) {
        posting_stops_halt(&state->stops, event->channel, head->time_us);
        raise_channel_halted(state, head, event);
        return;
    }
    if (event->reason == CHANNELS_ALERT_LOOK_FAILED) {
        raise_look_failed(state, head, event);
        return;
    }
    if (!nonzero_channel_id(event->pub_id)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    raise_pub_alert(state, head, event);
}

static void raise_refresh_failed(posting_alerts_state *state, const ev_head *head, const channels_ended *event) {
    uint8_t subject[EDITORIAL_ID_BYTES];
    bool key_missing = event->outcall_outcome == OUTCALL_OUTCOME_NOT_CONFIGURED;
    posting_alert_raise_req req;
    posting_alerts_channel_id(event->channel, subject);
    req = (posting_alert_raise_req){.subject = subject, .time_us = head->time_us,
                                    .kind = POSTING_ALERT_REFRESH_FAILED, .channel = event->channel,
                                    .reason = posting_renew_reason(key_missing, event->http_status)};
    posting_alerts_raise(state, &req);
}

static bool story_refused_valid(const ev_head *head, const channels_story_refused *event) {
    if (head->len != CHANNELS_STORY_REFUSED_BYTES) return false;
    if (!nonzero_channel_id(event->pub_id) || event->channel == 0 ||
        event->channel > CHANNELS_CHANNELS_MAX || event->reason < 1u || event->reason > 2u) {
        return false;
    }
    return posting_alerts_zero(event->reserved, sizeof event->reserved);
}

void posting_alerts_list_on_story_refused(posting_alerts_state *state, const ev_head *head,
                                          const channels_story_refused *event) {
    uint8_t post_id[EDITORIAL_ID_BYTES] = {0};
    const posting_alert_link *link;
    posting_alert_raise_req req;
    if (!story_refused_valid(head, event)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    link = posting_alerts_link_find(state, POSTING_ALERT_LINK_PUB, event->pub_id);
    if (link != NULL) memcpy(post_id, link->post_id, EDITORIAL_ID_BYTES);
    req = (posting_alert_raise_req){.subject = event->pub_id, .post_id = post_id, .time_us = head->time_us,
                                    .kind = POSTING_ALERT_PUB_ATTENTION, .channel = event->channel,
                                    .reason = event->reason == 1u ? POSTING_ALERT_REASON_NO_IMAGE : POSTING_ALERT_REASON_MANY_IMAGES};
    posting_alerts_raise(state, &req);
}

static bool chan_ended_valid(const ev_head *head, const channels_ended *event) {
    if (head->len < CHANNELS_ENDED_BYTES || head->len > CHANNELS_ENDED_BYTES + CHANNELS_REFUSAL_TEXT_MAX) {
        return false;
    }
    if (event->channel == 0 || event->channel > CHANNELS_CHANNELS_MAX) return false;
    if (event->result == 0 || event->result > CHANNELS_RESULT_MAX) return false;
    return posting_alerts_zero(event->reserved, sizeof event->reserved);
}

static bool ended_with_its_key(const channels_ended *event) {
    if (event->call == 0) return false;
    return event->outcall_outcome == OUTCALL_OUTCOME_OK || event->outcall_outcome == OUTCALL_OUTCOME_NOT_CONFIGURED || event->http_status != 0;
}

static void key_waits(posting_stops *stops, const channels_ended *event) {
    if (event->outcall_outcome == OUTCALL_OUTCOME_KEY_LOCKED) posting_stops_key_all(stops, POSTING_STOPS_KEY_LOCKED);
    else if (event->outcall_outcome == OUTCALL_OUTCOME_KEY_AWAY) posting_stops_key_missed(stops, event->channel);
    else if (ended_with_its_key(event)) posting_stops_key_came(stops, event->channel);
}

static uint8_t held_of(const channels_store_seen *event, uint32_t index) {
    return event->state == CHANNELS_STORE_REFUSES ? CHANNELS_STORE_KEY_REFUSED : event->held[index];
}

static bool take_held(posting_alerts_state *state, const channels_store_seen *event) {
    bool has_come = false;
    for (uint32_t index = 0; index < POSTING_ALERTS_KEYS; index++) {
        const uint8_t held = held_of(event, index);
        if (held == CHANNELS_STORE_KEY_NOT_KNOWN) continue;
        if (held == CHANNELS_STORE_KEY_THERE && state->keys[index].store_held > CHANNELS_STORE_KEY_THERE) has_come = true;
        state->keys[index].store_held = held;
    }
    return has_come;
}

static void name_the_stops(posting_alerts_state *state) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        posting_alert_record *record = &state->records[slot];
        if (record->active == 0 || record->kind != POSTING_ALERT_CHANNEL_HALTED) continue;
        if (record->reason == POSTING_HALT_NOT_CONFIGURED || posting_halt_ends_by_itself(record->reason)) record->reason = missing_key_reason(state);
    }
}

static bool stopped_for_a_key(const posting_alert_record *stop) {
    if (stop == NULL) return false;
    if (stop->kind == POSTING_ALERT_REFRESH_FAILED) return stop->reason == POSTING_RENEW_KEY_MISSING;
    return stop->reason == POSTING_HALT_NOT_CONFIGURED || posting_halt_ends_by_itself(stop->reason);
}

static void resume_after_a_key(posting_alerts_state *state, int64_t time_us) {
    for (uint8_t channel = 1; channel <= CHANNELS_CHANNELS_MAX; channel++) {
        if (!stopped_for_a_key(posting_alerts_stop_of(state, channel))) continue;
        posting_alerts_close_channel(state, channel);
        posting_stops_resume(&state->stops, channel, time_us);
    }
}

static void hear_of_the_keys(posting_alerts_state *state, const ev_head *head, const channels_store_seen *event) {
    posting_stops_key_store_open(&state->stops);
    if (take_held(state, event)) resume_after_a_key(state, head->time_us);
    name_the_stops(state);
}

void posting_alerts_list_on_store_seen(posting_alerts_state *state, const ev_head *head, const channels_store_seen *event) {
    if (!channels_store_seen_valid(event)) return;
    if (event->state == CHANNELS_STORE_OPEN || event->state == CHANNELS_STORE_REFUSES) hear_of_the_keys(state, head, event);
    else posting_stops_key_all(&state->stops, event->state == CHANNELS_STORE_LOCKED ? POSTING_STOPS_KEY_LOCKED : POSTING_STOPS_KEY_AWAY);
}

void posting_alerts_chan_ended_rows(posting_alerts_state *state, const ev_head *head,
                                                 const channels_ended *event) {
    if (!chan_ended_valid(head, event)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    key_waits(&state->stops, event);
    if (event->result == CHANNELS_RESULT_RATE_LIMITED) posting_stops_pause(&state->stops, event->channel, head->time_us, event->wait_s);
    if (event->operation != CHANNELS_OP_TOKEN_REFRESH) return;
    if (event->result == CHANNELS_RESULT_REFRESHED) {
        posting_alerts_close_channel(state, event->channel);
        posting_stops_resume(&state->stops, event->channel, head->time_us);
    } else if (event->result == CHANNELS_RESULT_AUTH_REFUSED) {
        posting_stops_halt(&state->stops, event->channel, head->time_us);
        raise_refresh_failed(state, head, event);
    }
}

static bool chan_confirmed_valid(const ev_head *head, const channels_confirmed *event) {
    if (head->len < CHANNELS_CONFIRMED_BYTES || head->len > CHANNELS_CONFIRMED_BYTES + CHANNELS_REMOTE_ID_MAX) {
        return false;
    }
    if (!nonzero_channel_id(event->pub_id)) return false;
    if (event->channel == 0 || event->channel > CHANNELS_CHANNELS_MAX) return false;
    return posting_alerts_zero(event->reserved, sizeof event->reserved);
}

void posting_alerts_list_on_chan_confirmed(posting_alerts_state *state, const ev_head *head,
                                                     const channels_confirmed *event) {
    if (!chan_confirmed_valid(head, event)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    posting_alerts_close_subject(state, POSTING_ALERT_NOT_SEEN, event->pub_id);
    close_look_failed(state, event->channel);
}
