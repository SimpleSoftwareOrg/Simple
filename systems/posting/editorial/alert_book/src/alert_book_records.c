#include <string.h>

#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

void posting_alerts_init(posting_alerts_state *state) {
    if (state != NULL) memset(state, 0, sizeof *state);
}

void posting_alerts_note_unapplied(posting_alerts_state *state) {
    if (state != NULL && state->unapplied < UINT32_MAX) state->unapplied += 1u;
}

bool posting_alerts_zero(const void *bytes, size_t count) {
    const uint8_t *cursor = bytes;
    if (cursor == NULL) return true;
    for (size_t index = 0; index < count; index++) {
        if (cursor[index] != 0) return false;
    }
    return true;
}

void posting_alerts_channel_id(uint8_t channel, uint8_t out[EDITORIAL_ID_BYTES]) {
    memset(out, 0, EDITORIAL_ID_BYTES);
    out[0] = channel;
}

static uint8_t severity_of(const posting_alert_raise_req *req) {
    bool wanted = req->kind == POSTING_ALERT_POST_MISSED && req->reason == MISSED_WORDS_CHANNEL_OFF;
    return wanted ? POSTING_ALERT_SEVERITY_INFO : posting_alerts_severity(req->kind);
}

static uint32_t find_record(const posting_alerts_state *state, uint8_t kind,
                            const uint8_t subject[EDITORIAL_ID_BYTES]) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &state->records[slot];
        if (record->active == 0 || record->kind != kind) continue;
        if (memcmp(record->subject, subject, EDITORIAL_ID_BYTES) == 0) return slot;
    }
    return POSTING_ALERTS_CAP;
}

bool posting_alerts_is_open(const posting_alerts_state *state, uint8_t kind, const uint8_t subject[EDITORIAL_ID_BYTES]) {
    return find_record(state, kind, subject) < POSTING_ALERTS_CAP;
}

const posting_alert_record *posting_alerts_record_of(const posting_alerts_state *state, uint8_t kind,
                                                     const uint8_t subject[EDITORIAL_ID_BYTES]) {
    uint32_t slot = find_record(state, kind, subject);
    return slot < POSTING_ALERTS_CAP ? &state->records[slot] : NULL;
}

static uint32_t find_free(const posting_alerts_state *state) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        if (state->records[slot].active == 0) return slot;
    }
    return POSTING_ALERTS_CAP;
}

static bool record_is_older(const posting_alert_record *left, const posting_alert_record *right) {
    if (left->severity != right->severity) return left->severity < right->severity;
    if (left->first_us != right->first_us) return left->first_us < right->first_us;
    if (left->kind != right->kind) return left->kind < right->kind;
    return memcmp(left->subject, right->subject, EDITORIAL_ID_BYTES) < 0;
}

static uint32_t choose_drop(const posting_alerts_state *state) {
    uint32_t chosen = POSTING_ALERTS_CAP;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &state->records[slot];
        if (record->active == 0) continue;
        if (chosen == POSTING_ALERTS_CAP || record_is_older(record, &state->records[chosen])) chosen = slot;
    }
    return chosen;
}

static bool is_finished(const posting_alerts_state *state, const posting_alert_record *record, int64_t time_us) {
    const posting_plan *plan = posting_plans_of(&state->plans, record->post_id);
    if (plan == NULL || plan->start_utc <= 0) return false;
    return posting_view_utc(time_us) - POSTING_ALERT_FINISHED_S > plan->start_utc;
}

static bool has_no_end(const posting_alerts_state *state, const posting_alert_record *record) {
    const posting_plan *plan = posting_plans_of(&state->plans, record->post_id);
    return plan != NULL && plan->start_utc == 0;
}

static uint32_t find_finished(const posting_alerts_state *state, int64_t time_us) {
    uint32_t chosen = POSTING_ALERTS_CAP;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &state->records[slot];
        if (record->active == 0 || !posting_alerts_ends_with_event(record->kind) || has_no_end(state, record)) continue;
        if (chosen == POSTING_ALERTS_CAP || record->first_us < state->records[chosen].first_us) chosen = slot;
    }
    if (chosen == POSTING_ALERTS_CAP || !is_finished(state, &state->records[chosen], time_us)) return POSTING_ALERTS_CAP;
    return chosen;
}

static void take_cause(posting_alert_record *record, const posting_alert_raise_req *req) {
    record->last_us = req->time_us;
    record->reason = req->reason;
    record->severity = severity_of(req);
    record->channel = req->channel;
    record->site_id = req->site_id;
    record->week_day = req->week_day;
    record->left_out = req->left_out;
    record->total = req->total;
    record->due_utc = req->due_utc;
    record->limit_s = req->limit_s;
    record->http_status = req->http_status;
    if (!posting_alerts_zero(req->post_id, EDITORIAL_ID_BYTES)) {
        memcpy(record->post_id, req->post_id, EDITORIAL_ID_BYTES);
    }
    if (record->count < UINT32_MAX) record->count += 1u;
}

static void fill_new(posting_alert_record *record, const posting_alert_raise_req *req) {
    memset(record, 0, sizeof *record);
    take_cause(record, req);
    record->first_us = req->time_us;
    memcpy(record->subject, req->subject, EDITORIAL_ID_BYTES);
    record->kind = req->kind;
    record->active = 1u;
}

static bool raise_req_valid(const posting_alert_raise_req *req) {
    if (req == NULL || req->kind == 0 || req->kind > POSTING_ALERT_MAX) return false;
    if (req->subject == NULL) return false;
    return !posting_alerts_zero(req->subject, EDITORIAL_ID_BYTES);
}

void posting_alerts_raise(posting_alerts_state *state, const posting_alert_raise_req *req) {
    uint32_t slot;
    if (state == NULL || !raise_req_valid(req)) {
        posting_alerts_note_unapplied(state);
        return;
    }
    slot = find_record(state, req->kind, req->subject);
    if (slot < POSTING_ALERTS_CAP) {
        take_cause(&state->records[slot], req);
        return;
    }
    slot = find_free(state);
    if (slot >= POSTING_ALERTS_CAP) slot = find_finished(state, req->time_us);
    if (slot >= POSTING_ALERTS_CAP) {
        slot = choose_drop(state);
        if (slot >= POSTING_ALERTS_CAP) return;
        if (state->dropped < UINT32_MAX) state->dropped += 1u;
    }
    fill_new(&state->records[slot], req);
}

void posting_alerts_close_subject(posting_alerts_state *state, uint8_t kind,
                                  const uint8_t subject[EDITORIAL_ID_BYTES]) {
    uint32_t slot;
    if (state == NULL || subject == NULL) return;
    slot = find_record(state, kind, subject);
    if (slot < POSTING_ALERTS_CAP) state->records[slot].active = 0;
}

static bool may_be_online(const posting_alert_record *record) {
    return record->kind == POSTING_ALERT_PUB_WAIT && record->reason == EDITORIAL_WAIT_UNKNOWN;
}

void posting_alerts_close_post(posting_alerts_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    if (state == NULL || post_id == NULL || posting_alerts_zero(post_id, EDITORIAL_ID_BYTES)) return;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        posting_alert_record *record = &state->records[slot];
        if (record->active == 0 || may_be_online(record)) continue;
        if (!posting_alerts_closes_with(record->kind, POSTING_ALERT_CLOSES_WITH_POST)) continue;
        if (memcmp(record->post_id, post_id, EDITORIAL_ID_BYTES) == 0) record->active = 0;
    }
}

static void close_of_pub(posting_alerts_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], bool is_online) {
    if (state == NULL || pub_id == NULL || posting_alerts_zero(pub_id, EDITORIAL_ID_BYTES)) return;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        posting_alert_record *record = &state->records[slot];
        if (record->active == 0) continue;
        if (!posting_alerts_closes_with(record->kind, POSTING_ALERT_CLOSES_WITH_PUB)) continue;
        if (is_online && posting_alerts_stays_while_online(record->kind, record->reason)) continue;
        if (memcmp(record->subject, pub_id, EDITORIAL_ID_BYTES) == 0) record->active = 0;
    }
}

void posting_alerts_close_pub(posting_alerts_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    close_of_pub(state, pub_id, false);
}

void posting_alerts_close_online(posting_alerts_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    close_of_pub(state, pub_id, true);
}

void posting_alerts_close_channel(posting_alerts_state *state, uint8_t channel) {
    if (state == NULL || channel == 0 || channel > EDITORIAL_CHANNELS_MAX) return;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        posting_alert_record *record = &state->records[slot];
        if (record->active == 0 || record->channel != channel) continue;
        if (posting_alerts_closes_with(record->kind, POSTING_ALERT_CLOSES_WITH_CHANNEL)) record->active = 0;
    }
}

void posting_alerts_desk_subject(uint16_t site_id, uint8_t reason, uint8_t out[EDITORIAL_ID_BYTES]) {
    uint32_t low = (uint32_t)site_id & 0xFFu;
    uint32_t high = ((uint32_t)site_id >> 8) & 0xFFu;
    memset(out, 0, EDITORIAL_ID_BYTES);
    memcpy(&out[0], &low, 1u);
    memcpy(&out[1], &high, 1u);
    memcpy(&out[2], &reason, 1u);
}

void posting_alerts_close_site_reason(posting_alerts_state *state, uint16_t site_id, uint8_t reason,
                                      uint32_t person) {
    uint8_t subject[EDITORIAL_ID_BYTES];
    if (state == NULL) return;
    posting_alerts_desk_subject(site_id, reason, subject);
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        posting_alert_record *record = &state->records[slot];
        if (record->active == 0 || record->kind != POSTING_ALERT_DESK_STOPPED) continue;
        if (memcmp(record->subject, subject, EDITORIAL_ID_BYTES) != 0) continue;
        record->active = 0;
        record->person = person;
    }
}
