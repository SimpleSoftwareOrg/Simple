#include "lib/base/core/narrow.h"
#include "systems/posting/editorial/posting_alerts/src/posting_alerts_internal.h"
#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"
#include "systems/posting/shared/posting_halt/posting_halt.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"
#include "systems/posting/shared/posting_renew/posting_renew.h"

_Static_assert(CHANNELS_CHANNELS_MAX <= 16, "every channel has a bit");

static bool has_bit(uint16_t bits, uint8_t channel) {
    return (bits >> (channel - 1u) & 1u) != 0u;
}

static uint16_t with_bit(uint16_t bits, uint8_t channel, bool is_set) {
    const uint32_t bit = UINT32_C(1) << (channel - 1u);
    const uint32_t changed = is_set ? bits | bit : bits & ~bit;
    return core_at_most_u16(changed, UINT16_MAX);
}

static uint32_t key_of(const posting_alerts_state *state, uint8_t channel) {
    if (channel == 0u || channel > CHANNELS_CHANNELS_MAX) return 0u;
    return posting_keys_of_channel(has_bit(state->bot_channels, channel), has_bit(state->test_channels, channel));
}

uint8_t posting_alerts_missing_key(const posting_alerts_state *state, uint8_t channel) {
    const uint32_t number = key_of(state, channel);
    uint8_t held;
    if (number == 0u || state->store_runs == 0u) return POSTING_HALT_NOT_CONFIGURED;
    held = state->keys[number - 1u].store_held;
    if (held == CHANNELS_STORE_KEY_REFUSED) return POSTING_HALT_NO_RIGHT_TO_KEY;
    return held > CHANNELS_STORE_KEY_THERE ? POSTING_HALT_NOT_IN_STORE : POSTING_HALT_NOT_CONFIGURED;
}

static uint8_t staff_reason(const posting_alerts_state *state) {
    const uint8_t held = state->keys[POSTING_KEYS_TELEGRAM_BOT_STAFF - 1].store_held;
    if (state->store_runs != 0u && held > CHANNELS_STORE_KEY_THERE) return POSTING_ALERT_REASON_STAFF_KEY_WAITS;
    return POSTING_ALERT_REASON_STAFF_NO_KEY;
}

static bool is_for_a_key(uint8_t reason) {
    return reason == POSTING_HALT_NOT_CONFIGURED || posting_halt_ends_by_itself(reason);
}

static void name_stop(const posting_alerts_state *state, posting_alert_record *record) {
    if (record->kind == POSTING_ALERT_CHANNEL_HALTED && is_for_a_key(record->reason)) {
        record->reason = posting_alerts_missing_key(state, record->channel);
        record->limit_s = posting_missed_limit(state->missed_limit_s);
    }
    if (record->kind != POSTING_ALERT_STAFF_BOT) return;
    if (record->reason != POSTING_ALERT_REASON_STAFF_NO_KEY && record->reason != POSTING_ALERT_REASON_STAFF_KEY_WAITS) return;
    record->reason = staff_reason(state);
}

void posting_alerts_name_stops(posting_alerts_state *state) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        if (state->records[slot].active != 0) name_stop(state, &state->records[slot]);
    }
}

static bool stopped_for_a_key(const posting_alert_record *stop) {
    if (stop == NULL) return false;
    if (stop->kind == POSTING_ALERT_REFRESH_FAILED) return stop->reason == POSTING_RENEW_KEY_MISSING;
    return is_for_a_key(stop->reason);
}

static void resume_after_a_key(posting_alerts_state *state, uint32_t came, int64_t time_us) {
    for (uint8_t channel = 1; channel <= CHANNELS_CHANNELS_MAX; channel++) {
        if ((came & posting_keys_bit(key_of(state, channel))) == 0u) continue;
        if (!stopped_for_a_key(posting_alerts_stop_of(state, channel))) continue;
        posting_alerts_close_channel(state, channel);
        posting_stops_resume(&state->stops, channel, time_us);
    }
}

static void take_held(posting_alerts_state *state, const channels_store_seen *event) {
    for (uint32_t index = 0; index < POSTING_ALERTS_KEYS; index++) {
        const uint8_t held = event->state == CHANNELS_STORE_REFUSES ? CHANNELS_STORE_KEY_REFUSED : event->held[index];
        if (held != CHANNELS_STORE_KEY_NOT_KNOWN) state->keys[index].store_held = held;
    }
}

static void hear_of_the_keys(posting_alerts_state *state, const ev_head *head, const channels_store_seen *event) {
    const uint32_t came = posting_keys_hear(&state->keys_told, event->held, event->version);
    if (event->state == CHANNELS_STORE_REFUSES) posting_keys_refuse(&state->keys_told);
    posting_stops_key_store_open(&state->stops);
    take_held(state, event);
    resume_after_a_key(state, came, head->time_us);
}

void posting_alerts_list_on_store_seen(posting_alerts_state *state, const ev_head *head, const channels_store_seen *event) {
    if (!channels_store_seen_valid(event)) return;
    state->store_runs = 1u;
    if (event->state == CHANNELS_STORE_OPEN || event->state == CHANNELS_STORE_REFUSES) hear_of_the_keys(state, head, event);
    else posting_stops_key_all(&state->stops, event->state == CHANNELS_STORE_LOCKED ? POSTING_STOPS_KEY_LOCKED : POSTING_STOPS_KEY_AWAY);
    posting_alerts_name_stops(state);
}

void posting_alerts_list_on_desc(posting_alerts_state *state, const ev_head *head, const editorial_channel_desc *event) {
    uint8_t last;
    (void)head;
    if (event->channel == 0u || event->channel > CHANNELS_CHANNELS_MAX || event->service > CHANNELS_SERVICES_MAX) return;
    if (event->mode < EDITORIAL_MODE_API || event->mode > EDITORIAL_MODE_DESK) return;
    last = posting_channel_mode_service(posting_stops_service_of(&state->stops, event->channel), event->mode, event->service);
    posting_stops_serves(&state->stops, event->channel, last);
    state->bot_channels = with_bit(state->bot_channels, event->channel, last == CHANNELS_SERVICE_BOT);
    posting_alerts_name_stops(state);
}

void posting_alerts_list_on_account(posting_alerts_state *state, const ev_head *head, const editorial_channel_account *event) {
    (void)head;
    if (event->channel == 0u || event->channel > CHANNELS_CHANNELS_MAX) return;
    state->test_channels = with_bit(state->test_channels, event->channel, event->account == EDITORIAL_ACCOUNT_TEST);
    posting_alerts_name_stops(state);
}
