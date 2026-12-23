#include <string.h>

#include "systems/posting/editorial/posting_alerts/src/posting_alerts_internal.h"

static const uint8_t ALERT_SEVERITIES[POSTING_ALERT_MAX + 1] = {
    0, POSTING_ALERT_SEVERITY_PERSON, POSTING_ALERT_SEVERITY_PERSON, POSTING_ALERT_SEVERITY_PERSON,
    POSTING_ALERT_SEVERITY_PERSON, POSTING_ALERT_SEVERITY_PERSON, POSTING_ALERT_SEVERITY_PERSON,
    POSTING_ALERT_SEVERITY_PERSON, POSTING_ALERT_SEVERITY_PERSON, POSTING_ALERT_SEVERITY_INFO,
    POSTING_ALERT_SEVERITY_PERSON, POSTING_ALERT_SEVERITY_PERSON, POSTING_ALERT_SEVERITY_PERSON,
    POSTING_ALERT_SEVERITY_PERSON, POSTING_ALERT_SEVERITY_PERSON, POSTING_ALERT_SEVERITY_PERSON
};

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

uint8_t posting_alerts_severity(uint8_t kind) {
    if (kind == 0 || kind > POSTING_ALERT_MAX) return 0;
    return ALERT_SEVERITIES[kind];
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

static void take_cause(posting_alert_record *record, const posting_alert_raise_req *req) {
    record->last_us = req->time_us;
    record->reason = req->reason;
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
    record->severity = posting_alerts_severity(req->kind);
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

static bool closes_with_post(uint8_t kind) {
    return kind == POSTING_ALERT_DRAFT_WAIT || kind == POSTING_ALERT_PUB_WAIT ||
           kind == POSTING_ALERT_UNKNOWN_GAVE_UP || kind == POSTING_ALERT_POST_GONE ||
           kind == POSTING_ALERT_REJECTED_AFTER || kind == POSTING_ALERT_MANUAL_PACK ||
           kind == POSTING_ALERT_PUB_ATTENTION || kind == POSTING_ALERT_POST_MISSED ||
           kind == POSTING_ALERT_APPROVAL_LOST || kind == POSTING_ALERT_POST_FAILED;
}

void posting_alerts_close_post(posting_alerts_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    if (state == NULL || post_id == NULL || posting_alerts_zero(post_id, EDITORIAL_ID_BYTES)) return;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        posting_alert_record *record = &state->records[slot];
        if (record->active == 0 || !closes_with_post(record->kind)) continue;
        if (memcmp(record->post_id, post_id, EDITORIAL_ID_BYTES) == 0) record->active = 0;
    }
}

static bool pub_subject_kind(uint8_t kind) {
    return kind == POSTING_ALERT_PUB_WAIT || kind == POSTING_ALERT_UNKNOWN_GAVE_UP ||
           kind == POSTING_ALERT_POST_GONE || kind == POSTING_ALERT_REJECTED_AFTER ||
           kind == POSTING_ALERT_MANUAL_PACK || kind == POSTING_ALERT_PUB_ATTENTION;
}

void posting_alerts_close_pub(posting_alerts_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    if (state == NULL || pub_id == NULL || posting_alerts_zero(pub_id, EDITORIAL_ID_BYTES)) return;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        posting_alert_record *record = &state->records[slot];
        if (record->active == 0) continue;
        if (pub_subject_kind(record->kind) && memcmp(record->subject, pub_id, EDITORIAL_ID_BYTES) == 0) {
            record->active = 0;
        }
    }
}

void posting_alerts_close_channel(posting_alerts_state *state, uint8_t channel) {
    if (state == NULL || channel == 0 || channel > EDITORIAL_CHANNELS_MAX) return;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        posting_alert_record *record = &state->records[slot];
        if (record->active == 0 || record->channel != channel) continue;
        if (record->kind == POSTING_ALERT_CHANNEL_HALTED || record->kind == POSTING_ALERT_REFRESH_FAILED) {
            record->active = 0;
        }
    }
}

static void link_store(posting_alerts_state *state, const posting_alert_link *value) {
    uint32_t slot;
    if (state == NULL || value == NULL || posting_alerts_zero(value->key, EDITORIAL_ID_BYTES)) return;
    slot = state->link_head % POSTING_ALERTS_LINKS;
    state->links[slot] = *value;
    state->links[slot].used = 1u;
    state->link_head = (slot + 1u) % POSTING_ALERTS_LINKS;
    if (state->link_count < POSTING_ALERTS_LINKS) state->link_count += 1u;
}

static void link_value(posting_alert_link *value, uint8_t link_kind, const uint8_t key[EDITORIAL_ID_BYTES]) {
    memset(value, 0, sizeof *value);
    memcpy(value->key, key, EDITORIAL_ID_BYTES);
    value->kind = link_kind;
    value->used = 1u;
}

void posting_alerts_link_pub(posting_alerts_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                             const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_alert_link value;
    if (pub_id == NULL) return;
    link_value(&value, POSTING_ALERT_LINK_PUB, pub_id);
    memcpy(value.pub_id, pub_id, EDITORIAL_ID_BYTES);
    if (post_id != NULL) memcpy(value.post_id, post_id, EDITORIAL_ID_BYTES);
    link_store(state, &value);
}

void posting_alerts_link_job(posting_alerts_state *state, const uint8_t job_id[EDITORIAL_ID_BYTES],
                             const uint8_t pub_id[EDITORIAL_ID_BYTES], const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_alert_link value;
    if (job_id == NULL) return;
    link_value(&value, POSTING_ALERT_LINK_JOB, job_id);
    if (pub_id != NULL) memcpy(value.pub_id, pub_id, EDITORIAL_ID_BYTES);
    if (post_id != NULL) memcpy(value.post_id, post_id, EDITORIAL_ID_BYTES);
    link_store(state, &value);
}

const posting_alert_link *posting_alerts_link_find(const posting_alerts_state *state, uint8_t link_kind,
                                                   const uint8_t key[EDITORIAL_ID_BYTES]) {
    if (state == NULL || key == NULL) return NULL;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_LINKS; slot++) {
        const posting_alert_link *link = &state->links[slot];
        if (link->used == 0 || link->kind != link_kind) continue;
        if (memcmp(link->key, key, EDITORIAL_ID_BYTES) == 0) return link;
    }
    return NULL;
}

bool posting_alerts_linked_pub_is(const posting_alerts_state *state, const uint8_t job_id[EDITORIAL_ID_BYTES],
                                  const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const posting_alert_link *link = posting_alerts_link_find(state, POSTING_ALERT_LINK_JOB, job_id);
    return link != NULL && memcmp(link->pub_id, pub_id, EDITORIAL_ID_BYTES) == 0;
}

bool posting_alerts_linked_post_is(const posting_alerts_state *state, const uint8_t job_id[EDITORIAL_ID_BYTES],
                                   const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posting_alert_link *link = posting_alerts_link_find(state, POSTING_ALERT_LINK_JOB, job_id);
    return link != NULL && memcmp(link->post_id, post_id, EDITORIAL_ID_BYTES) == 0;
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
