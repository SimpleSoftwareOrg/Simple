#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/assist/desk_jobs/src/desk_jobs_internal.h"

static void mark_unapplied(desk_jobs_state *state) {
    if (state->unapplied < UINT32_MAX) state->unapplied += 1;
}

static uint32_t next_evidence_slot(desk_jobs_state *state, const uint8_t pub_id[ASSIST_ID_BYTES]) {
    uint32_t existing = desk_find_evidence_by_pub(state, pub_id);
    uint32_t slot;
    if (existing != DESK_NO_SLOT) return existing;
    if (state->evidence_count < DESK_EVIDENCE_CAP) {
        slot = state->evidence_count;
        state->evidence_count += 1;
        return slot;
    }
    slot = state->evidence_head % DESK_EVIDENCE_CAP;
    state->evidence_head = (slot + 1u) % DESK_EVIDENCE_CAP;
    return slot;
}

static void close_open_slot(desk_jobs_state *state, uint32_t slot) {
    memset(&state->open_jobs[slot], 0, sizeof state->open_jobs[slot]);
    if (state->open_count > 0) state->open_count -= 1;
}

static bool playbook_event_valid(const assist_playbook_set *event, ev_bytes tail) {
    if (event->channel == 0 || event->channel > ASSIST_CHANNELS_MAX) return false;
    if (!desk_all_zero(event->reserved, sizeof event->reserved)) return false;
    if (event->name_bytes == 0 || event->name_bytes > ASSIST_PLAYBOOK_NAME_MAX) return false;
    if (tail.len != event->name_bytes || tail.bytes == NULL) return false;
    if (desk_all_zero(event->playbook_hash, ASSIST_HASH_BYTES)) return false;
    return desk_playbook_name_valid((const char *)tail.bytes, event->name_bytes);
}

static void store_playbook_slot(desk_jobs_state *state, const assist_playbook_set *event, const unsigned char *name) {
    desk_playbook_slot *slot = &state->playbooks[event->channel - 1u];
    memset(slot, 0, sizeof *slot);
    memcpy(slot->playbook_hash, event->playbook_hash, ASSIST_HASH_BYTES);
    memcpy(slot->playbook_name, name, event->name_bytes);
    slot->name_bytes = event->name_bytes;
    slot->present = 1;
}

void desk_jobs_jobs_on_playbook_set(void *raw_state, const ev_head *head, const assist_playbook_set *event,
                                    ev_bytes tail) {
    desk_jobs_state *state = raw_state;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (!playbook_event_valid(event, tail)) {
        mark_unapplied(state);
        return;
    }
    store_playbook_slot(state, event, tail.bytes);
}

static bool job_opened_valid(const assist_job_opened *event) {
    if (event->channel == 0 || event->channel > ASSIST_CHANNELS_MAX) return false;
    if (event->revision == 0 || event->attempt > ASSIST_ATTEMPTS_MAX) return false;
    if (desk_all_zero(event->job_id, ASSIST_ID_BYTES) || desk_all_zero(event->pub_id, ASSIST_ID_BYTES) ||
        desk_all_zero(event->post_id, ASSIST_ID_BYTES)) {
        return false;
    }
    if (desk_all_zero(event->approval_hash, ASSIST_HASH_BYTES) ||
        desk_all_zero(event->playbook_hash, ASSIST_HASH_BYTES)) {
        return false;
    }
    return desk_playbook_name_valid(event->playbook_name, event->playbook_name_bytes);
}

static void store_open_job(desk_jobs_state *state, uint32_t slot, const assist_job_opened *event) {
    desk_open_job *job = &state->open_jobs[slot];
    memset(job, 0, sizeof *job);
    memcpy(job->job_id, event->job_id, ASSIST_ID_BYTES);
    memcpy(job->pub_id, event->pub_id, ASSIST_ID_BYTES);
    memcpy(job->post_id, event->post_id, ASSIST_ID_BYTES);
    job->due_utc = event->due_utc;
    state->open_order += 1;
    job->opened_seq = state->open_order;
    job->revision = event->revision;
    job->attempt = event->attempt;
    job->state = DESK_JOB_UNCLAIMED;
    job->channel = event->channel;
    job->playbook_name_bytes = event->playbook_name_bytes;
    memcpy(job->approval_hash, event->approval_hash, ASSIST_HASH_BYTES);
    memcpy(job->playbook_hash, event->playbook_hash, ASSIST_HASH_BYTES);
    memcpy(job->playbook_name, event->playbook_name, event->playbook_name_bytes);
    state->open_count += 1;
}

static void clear_pending_pub(desk_jobs_state *state, const uint8_t pub_id[ASSIST_ID_BYTES]) {
    for (uint32_t idx = 0; idx < DESK_JOBS_PENDING_CAP; idx++) {
        if (state->pending_used[idx] != 0 && memcmp(state->pending_due[idx].pub_id, pub_id, ASSIST_ID_BYTES) == 0) {
            state->pending_used[idx] = 0;
            memset(&state->pending_due[idx], 0, sizeof state->pending_due[idx]);
            if (state->pending_count > 0) state->pending_count -= 1u;
        }
    }
}

static bool has_pending_pub(const desk_jobs_state *state, const uint8_t pub_id[ASSIST_ID_BYTES]) {
    for (uint32_t idx = 0; idx < DESK_JOBS_PENDING_CAP; idx++) {
        if (state->pending_used[idx] != 0 && memcmp(state->pending_due[idx].pub_id, pub_id, ASSIST_ID_BYTES) == 0) {
            return true;
        }
    }
    return false;
}

static bool queue_pending_due(desk_jobs_state *state, const editorial_pub_due *event) {
    for (uint32_t idx = 0; idx < DESK_JOBS_PENDING_CAP; idx++) {
        if (state->pending_used[idx] == 0) {
            state->pending_due[idx] = *event;
            state->pending_used[idx] = 1u;
            state->pending_count += 1u;
            return true;
        }
    }
    return false;
}

void desk_jobs_jobs_on_pub_due(void *raw_state, const ev_head *head, const editorial_pub_due *event) {
    desk_jobs_state *state = raw_state;
    (void)head;
    if (state == NULL || event == NULL || event->mode != EDITORIAL_MODE_DESK) return;
    if (desk_find_open_by_pub(state, event->pub_id) != DESK_NO_SLOT ||
        desk_find_evidence_by_pub(state, event->pub_id) != DESK_NO_SLOT) {
        return;
    }
    if (has_pending_pub(state, event->pub_id)) return;
    if (!queue_pending_due(state, event)) mark_unapplied(state);
}

void desk_jobs_jobs_on_clock_tick(void *raw_state, const ev_head *head, const clock_tick *event) {
    desk_jobs_state *state = raw_state;
    (void)head;
    (void)event;
    if (state != NULL) state->wake_s = 0;
}

void desk_jobs_jobs_on_clock_wake(void *raw_state, const ev_head *head, const clock_wake *event) {
    desk_jobs_state *state = raw_state;
    (void)head;
    if (state != NULL && event != NULL) state->wake_s = clockwake_fold(state->wake_s, event);
}

static bool job_already_seen(const desk_jobs_state *state, const assist_job_opened *event) {
    return desk_find_open_by_pub(state, event->pub_id) != DESK_NO_SLOT ||
           desk_find_open_by_job(state, event->job_id) != DESK_NO_SLOT ||
           desk_find_evidence_by_pub(state, event->pub_id) != DESK_NO_SLOT;
}

void desk_jobs_jobs_on_job_opened(void *raw_state, const ev_head *head, const assist_job_opened *event) {
    desk_jobs_state *state = raw_state;
    uint32_t slot;
    (void)head;
    if (state == NULL || event == NULL || !job_opened_valid(event)) {
        if (state != NULL) mark_unapplied(state);
        return;
    }
    clear_pending_pub(state, event->pub_id);
    if (job_already_seen(state, event)) return;
    slot = desk_find_free_open_slot(state);
    if (slot == DESK_NO_SLOT || desk_safe_open_count(state) >= DESK_JOBS_OPEN_CAP) {
        mark_unapplied(state);
        return;
    }
    store_open_job(state, slot, event);
}

static bool claimed_event_valid(const assist_job_claimed *event) {
    if (event->lease_seq == 0 || event->lease_seq > (uint64_t)INT64_MAX || event->worker_id == 0) return false;
    return desk_all_zero(event->reserved, sizeof event->reserved);
}

static void apply_claim(desk_jobs_state *state, uint32_t slot, const assist_job_claimed *event) {
    desk_open_job *job = &state->open_jobs[slot];
    job->state = DESK_JOB_CLAIMED;
    job->lease_seq = event->lease_seq;
    job->lease_end_utc = event->lease_end_utc;
    job->worker_id = event->worker_id;
    if (event->lease_seq > state->next_lease_seq) state->next_lease_seq = event->lease_seq;
}

void desk_jobs_jobs_on_job_claimed(void *raw_state, const ev_head *head, const assist_job_claimed *event) {
    desk_jobs_state *state = raw_state;
    uint32_t slot;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (!claimed_event_valid(event)) {
        mark_unapplied(state);
        return;
    }
    slot = desk_find_open_by_job(state, event->job_id);
    if (slot == DESK_NO_SLOT || state->open_jobs[slot].state != DESK_JOB_UNCLAIMED) {
        mark_unapplied(state);
        return;
    }
    apply_claim(state, slot, event);
}

static bool expired_event_valid(const assist_lease_expired *event) {
    if (event->lease_seq == 0 || event->worker_id == 0) return false;
    if (event->channel == 0 || event->channel > ASSIST_CHANNELS_MAX) return false;
    return desk_all_zero(event->reserved, sizeof event->reserved);
}

static void record_expired(desk_jobs_state *state, uint32_t slot) {
    const desk_open_job *job = &state->open_jobs[slot];
    desk_evidence_record *record = &state->evidence[next_evidence_slot(state, job->pub_id)];
    memset(record, 0, sizeof *record);
    memcpy(record->pub_id, job->pub_id, ASSIST_ID_BYTES);
    memcpy(record->job_id, job->job_id, ASSIST_ID_BYTES);
    record->lease_seq = job->lease_seq;
    record->channel = job->channel;
    record->state = DESK_JOB_EXPIRED;
    close_open_slot(state, slot);
}

static bool expired_matches_job(const desk_open_job *job, const assist_lease_expired *event) {
    return job->state == DESK_JOB_CLAIMED && job->lease_seq == event->lease_seq &&
           job->worker_id == event->worker_id;
}

void desk_jobs_jobs_on_lease_expired(void *raw_state, const ev_head *head, const assist_lease_expired *event) {
    desk_jobs_state *state = raw_state;
    uint32_t slot;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (!expired_event_valid(event)) {
        mark_unapplied(state);
        return;
    }
    slot = desk_find_open_by_job(state, event->job_id);
    if (slot == DESK_NO_SLOT || !expired_matches_job(&state->open_jobs[slot], event)) {
        mark_unapplied(state);
        return;
    }
    record_expired(state, slot);
}

static bool report_stop_valid(const assist_job_reported *event) {
    if (event->result == ASSIST_RESULT_STOPPED) {
        return event->stop_reason >= ASSIST_STOP_PLAYBOOK && event->stop_reason <= ASSIST_STOP_IO;
    }
    return event->stop_reason == ASSIST_STOP_NONE;
}

static bool report_tail_valid(const assist_job_reported *event, ev_bytes tail) {
    uint32_t expected_evidence = (uint32_t)event->evidence_count * ASSIST_HASH_BYTES;
    if (!report_stop_valid(event)) return false;
    if (event->result != ASSIST_RESULT_LIVE && event->url_bytes != 0) return false;
    if (event->evidence_bytes != expected_evidence || event->url_bytes > ASSIST_URL_MAX) return false;
    if (tail.len != expected_evidence + (uint32_t)event->url_bytes) return false;
    if (tail.len == 0) return true;
    if (tail.bytes == NULL) return false;
    return desk_url_valid((const char *)(tail.bytes + expected_evidence), event->url_bytes);
}

static bool report_event_valid(const assist_job_reported *event, ev_bytes tail) {
    if (event->lease_seq == 0 || event->worker_id == 0) return false;
    if (event->channel == 0 || event->channel > ASSIST_CHANNELS_MAX) return false;
    if (event->submitted > 1u || event->evidence_count > ASSIST_EVIDENCE_MAX) return false;
    if (!desk_all_zero(event->reserved, sizeof event->reserved)) return false;
    if (event->result < ASSIST_RESULT_LIVE || event->result > ASSIST_RESULT_STOPPED) return false;
    return report_tail_valid(event, tail);
}

static void record_reported(desk_jobs_state *state, uint32_t slot, const assist_job_reported *event, ev_bytes tail) {
    const desk_open_job *job = &state->open_jobs[slot];
    desk_evidence_record *record = &state->evidence[next_evidence_slot(state, job->pub_id)];
    memset(record, 0, sizeof *record);
    memcpy(record->pub_id, job->pub_id, ASSIST_ID_BYTES);
    memcpy(record->job_id, job->job_id, ASSIST_ID_BYTES);
    record->lease_seq = job->lease_seq;
    record->count = event->evidence_count;
    record->result = event->result;
    record->stop_reason = event->stop_reason;
    record->channel = job->channel;
    record->state = DESK_JOB_REPORTED;
    for (uint8_t idx = 0; idx < event->evidence_count && idx < ASSIST_EVIDENCE_MAX; idx++) {
        memcpy(record->hashes[idx], tail.bytes + (size_t)idx * ASSIST_HASH_BYTES, ASSIST_HASH_BYTES);
    }
    close_open_slot(state, slot);
}

static bool report_matches_job(const desk_open_job *job, const assist_job_reported *event) {
    return job->state == DESK_JOB_CLAIMED && job->lease_seq == event->lease_seq &&
           job->worker_id == event->worker_id && job->channel == event->channel;
}

void desk_jobs_jobs_on_job_reported(void *raw_state, const ev_head *head, const assist_job_reported *event,
                                    ev_bytes tail) {
    desk_jobs_state *state = raw_state;
    uint32_t slot;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (!report_event_valid(event, tail)) {
        mark_unapplied(state);
        return;
    }
    slot = desk_find_open_by_job(state, event->job_id);
    if (slot == DESK_NO_SLOT || !report_matches_job(&state->open_jobs[slot], event)) {
        mark_unapplied(state);
        return;
    }
    record_reported(state, slot, event, tail);
}

void desk_jobs_jobs_on_rejected(void *raw_state, const ev_head *head, const assist_rejected *event) {
    desk_jobs_state *state = raw_state;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (event->reason < ASSIST_REJECTED_FULL || event->reason > ASSIST_REJECTED_BAD_STATE ||
        !desk_all_zero(event->reserved, sizeof event->reserved)) {
        mark_unapplied(state);
        return;
    }
    clear_pending_pub(state, event->subject);
}

static bool fold_reported(desk_jobs_state *state, const ev_head *head, const unsigned char *bytes) {
    assist_job_reported event;
    uint32_t fixed = desk_u32_of_size(sizeof event);
    ev_bytes tail;
    if (head->len < fixed || head->len > fixed + ASSIST_REPORT_TAIL_MAX) {
        mark_unapplied(state);
        return false;
    }
    memcpy(&event, bytes, sizeof event);
    tail.bytes = bytes + fixed;
    tail.len = head->len - fixed;
    tail.reserved = 0;
    desk_jobs_jobs_on_job_reported(state, head, &event, tail);
    return true;
}

static bool fold_playbook(desk_jobs_state *state, const ev_head *head, const unsigned char *bytes) {
    assist_playbook_set event;
    uint32_t fixed = desk_u32_of_size(sizeof event);
    ev_bytes tail;
    if (head->len < fixed || head->len > fixed + ASSIST_PLAYBOOK_NAME_MAX) {
        mark_unapplied(state);
        return false;
    }
    memcpy(&event, bytes, sizeof event);
    tail.bytes = bytes + fixed;
    tail.len = head->len - fixed;
    tail.reserved = 0;
    desk_jobs_jobs_on_playbook_set(state, head, &event, tail);
    return true;
}

static bool fold_fixed(desk_jobs_state *state, const ev_head *head, const unsigned char *bytes) {
    if (head->kind == ASSIST_JOB_OPENED && head->len == sizeof(assist_job_opened)) {
        assist_job_opened event;
        memcpy(&event, bytes, sizeof event);
        desk_jobs_jobs_on_job_opened(state, head, &event);
        return true;
    }
    if (head->kind == ASSIST_JOB_CLAIMED && head->len == sizeof(assist_job_claimed)) {
        assist_job_claimed event;
        memcpy(&event, bytes, sizeof event);
        desk_jobs_jobs_on_job_claimed(state, head, &event);
        return true;
    }
    if (head->kind != ASSIST_LEASE_EXPIRED || head->len != sizeof(assist_lease_expired)) return false;
    assist_lease_expired event;
    memcpy(&event, bytes, sizeof event);
    desk_jobs_jobs_on_lease_expired(state, head, &event);
    return true;
}

bool desk_jobs_fold(desk_jobs_state *state, const ev_head *head, const void *payload) {
    const unsigned char *bytes = payload;
    if (state == NULL || head == NULL || (head->len > 0 && bytes == NULL)) return false;
    if (fold_fixed(state, head, bytes)) return true;
    if (head->kind == ASSIST_REJECTED && head->len == sizeof(assist_rejected)) {
        assist_rejected event;
        memcpy(&event, bytes, sizeof event);
        desk_jobs_jobs_on_rejected(state, head, &event);
        return true;
    }
    if (head->kind == ASSIST_JOB_REPORTED) return fold_reported(state, head, bytes);
    if (head->kind == ASSIST_PLAYBOOK_SET) return fold_playbook(state, head, bytes);
    mark_unapplied(state);
    return false;
}
