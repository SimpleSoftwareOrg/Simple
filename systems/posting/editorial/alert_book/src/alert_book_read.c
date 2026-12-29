#include <string.h>

#include "systems/posting/editorial/alert_book/alert_book_write.h"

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

bool posting_alerts_is_refusal(uint8_t reason) {
    return reason == POSTING_ALERT_REASON_DELETE_REFUSED || reason == POSTING_ALERT_REASON_CHANGE_REFUSED ||
           reason == POSTING_ALERT_REASON_PLACE_MOVED || reason == POSTING_ALERT_REASON_CANNOT_DELETE;
}

const posting_alert_record *posting_alerts_refused_of(const posting_alerts_state *state,
                                                      const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &state->records[slot];
        if (record->active == 0 || record->kind != POSTING_ALERT_PUB_ATTENTION) continue;
        if (!posting_alerts_is_refusal(record->reason)) continue;
        if (memcmp(record->post_id, post_id, EDITORIAL_ID_BYTES) == 0) return record;
    }
    return NULL;
}

const posting_alert_record *posting_alerts_after_live(const posting_alerts_state *state,
                                                      const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posting_alert_record *gone = open_of_post(state, POSTING_ALERT_POST_GONE, post_id);
    return gone != NULL ? gone : open_of_post(state, POSTING_ALERT_REJECTED_AFTER, post_id);
}

const posting_alert_record *posting_alerts_desk_of(const posting_alerts_state *state,
                                                   const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posting_alert_record *best = NULL;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &state->records[slot];
        if (record->active == 0 || record->kind != POSTING_ALERT_DESK_STOPPED) continue;
        if (memcmp(record->post_id, post_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (best == NULL || record->last_us > best->last_us) best = record;
    }
    return best;
}

const posting_alert_record *posting_alerts_stop_of(const posting_alerts_state *state, uint8_t channel) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &state->records[slot];
        if (record->active == 0 || posting_alerts_stop_kind(record->kind) != POSTING_ALERT_CHANNEL_HALTED) continue;
        if (record->channel == channel) return record;
    }
    return NULL;
}

uint16_t posting_alerts_site_of(const posting_alerts_state *state, uint8_t channel) {
    uint16_t site_id;
    if (state == NULL || channel == 0 || channel > EDITORIAL_CHANNELS_MAX) return 0;
    site_id = state->site_ids[channel - 1u];
    return site_id != 0 ? site_id : (uint16_t)channel;
}

static uint32_t channel_bit(uint8_t channel) {
    return channel == 0 || channel > EDITORIAL_CHANNELS_MAX ? 0u : 1u << (channel - 1u);
}

void posting_alerts_note_switch(posting_alerts_state *state, uint8_t channel, bool enabled) {
    uint32_t bits = state->switched_on;
    if (enabled) bits |= channel_bit(channel);
    else bits &= ~channel_bit(channel);
    memcpy(&state->switched_on, &bits, sizeof state->switched_on);
}

bool posting_alerts_switched_off(const posting_alerts_state *state, uint8_t channel) {
    return (state->switched_on & channel_bit(channel)) == 0;
}

posting_halt_next posting_alerts_stop_next(const posting_alerts_state *state, const posting_alert_record *stop) {
    if (stop == NULL || stop->kind != POSTING_ALERT_CHANNEL_HALTED) return POSTING_HALT_NEXT_PERSON;
    return posting_halt_next_of(stop->reason, !posting_alerts_switched_off(state, stop->channel));
}

uint32_t posting_alerts_active(const posting_alerts_state *state) {
    uint32_t total = 0;
    if (state == NULL) return 0;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        if (state->records[slot].active != 0) total += 1u;
    }
    return total;
}

uint32_t posting_alerts_dropped(const posting_alerts_state *state) {
    return state == NULL ? 0u : state->dropped;
}

uint32_t posting_alerts_unapplied(const posting_alerts_state *state) {
    return state == NULL ? 0u : state->unapplied;
}

posting_alerts_key_state posting_alerts_key_of(const posting_alerts_state *state, uint32_t number) {
    uint8_t value;
    if (state == NULL || number == 0u || number > POSTING_ALERTS_KEYS) return POSTING_ALERTS_KEY_UNKNOWN;
    value = state->keys[number - 1u].state;
    if (value == POSTING_ALERTS_KEY_THERE) return POSTING_ALERTS_KEY_THERE;
    if (value == POSTING_ALERTS_KEY_MISSING) return POSTING_ALERTS_KEY_MISSING;
    return POSTING_ALERTS_KEY_UNKNOWN;
}
