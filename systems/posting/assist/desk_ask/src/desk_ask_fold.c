#include <string.h>

#include "systems/posting/assist/desk_ask/src/desk_ask_internal.h"

static void desk_ask_bump_unapplied(desk_ask_state *state) {
    if (state->unapplied < UINT32_MAX) state->unapplied += 1u;
}

void desk_ask_init(desk_ask_state *state) {
    if (state == NULL) return;
    memset(state, 0, sizeof *state);
    state->lease_minutes = DESK_ASK_LEASE_DEFAULT_MIN;
}

static uint32_t desk_ask_find_caller(const desk_ask_state *state, uint32_t person) {
    for (uint32_t idx = 0; idx < DESK_ASK_CALLERS_CAP; idx++) {
        if (state->callers[idx].used != 0 && state->callers[idx].person == person) return idx;
    }
    return DESK_ASK_NO_SLOT;
}

static uint32_t desk_ask_find_free_caller(const desk_ask_state *state) {
    for (uint32_t idx = 0; idx < DESK_ASK_CALLERS_CAP; idx++) {
        if (state->callers[idx].used == 0) return idx;
    }
    return DESK_ASK_NO_SLOT;
}

static void desk_ask_apply_caller(desk_ask_state *state, uint32_t person, uint8_t enabled) {
    uint32_t slot = desk_ask_find_caller(state, person);
    if (slot != DESK_ASK_NO_SLOT && enabled == 0) {
        state->callers[slot] = (desk_ask_caller){0};
        if (state->caller_count > 0) state->caller_count -= 1u;
        return;
    }
    if (slot != DESK_ASK_NO_SLOT || enabled == 0) return;
    slot = desk_ask_find_free_caller(state);
    if (slot == DESK_ASK_NO_SLOT) { desk_ask_bump_unapplied(state); return; }
    state->callers[slot] = (desk_ask_caller){.person = person, .enabled = 1u, .used = 1u};
    state->caller_count += 1u;
}

void desk_ask_state_on_desk_caller_set(void *raw_state, const ev_head *head, const assist_desk_caller_set *event) {
    desk_ask_state *state = raw_state;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (event->person == 0 || event->enabled > 1u || !desk_ask_all_zero(event->reserved, sizeof event->reserved)) {
        desk_ask_bump_unapplied(state);
        return;
    }
    desk_ask_apply_caller(state, event->person, event->enabled);
}

void desk_ask_state_on_desk_site_set(void *raw_state, const ev_head *head, const assist_desk_site_set *event) {
    desk_ask_state *state = raw_state;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (event->site_id == 0 || event->channel == 0 || event->channel > ASSIST_CHANNELS_MAX ||
        event->flags > ASSIST_DESK_FLAGS_MAX || !desk_ask_all_zero(event->reserved, sizeof event->reserved)) {
        desk_ask_bump_unapplied(state);
        return;
    }
    state->sites[event->channel - 1u] = (desk_ask_site){.site_id = event->site_id, .flags = event->flags,
                                                        .present = 1u};
}

void desk_ask_state_on_desk_lease_minutes_set(void *raw_state, const ev_head *head,
                                              const assist_desk_lease_minutes_set *event) {
    desk_ask_state *state = raw_state;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (event->lease_minutes < DESK_ASK_LEASE_MIN || event->lease_minutes > DESK_ASK_LEASE_MAX ||
        !desk_ask_all_zero(event->reserved, sizeof event->reserved)) {
        desk_ask_bump_unapplied(state);
        return;
    }
    state->lease_minutes = event->lease_minutes;
}

static uint32_t desk_ask_find_free_lease(const desk_ask_state *state) {
    for (uint32_t idx = 0; idx < DESK_ASK_LEASES_CAP; idx++) {
        if (state->leases[idx].used == 0) return idx;
    }
    return DESK_ASK_NO_SLOT;
}

static uint32_t desk_ask_next_history_slot(desk_ask_state *state, const uint8_t job_id[ASSIST_ID_BYTES]) {
    uint32_t slot = desk_ask_find_history_by_job(state, job_id);
    if (slot != DESK_ASK_NO_SLOT) return slot;
    if (state->history_count < DESK_ASK_HISTORY_CAP) {
        slot = state->history_count;
        state->history_count += 1u;
        return slot;
    }
    slot = state->history_head % DESK_ASK_HISTORY_CAP;
    state->history_head = (slot + 1u) % DESK_ASK_HISTORY_CAP;
    return slot;
}

static void desk_ask_store_history(desk_ask_state *state, const desk_ask_history *item) {
    uint32_t slot = desk_ask_next_history_slot(state, item->job_id);
    state->history[slot] = *item;
}

static void desk_ask_close_lease(desk_ask_state *state, uint32_t slot) {
    memset(&state->leases[slot], 0, sizeof state->leases[slot]);
    if (state->lease_count > 0) state->lease_count -= 1u;
}

static bool desk_ask_claimed_valid(const assist_job_claimed *event) {
    if (event->lease_seq == 0 || event->lease_seq > (uint64_t)INT64_MAX || event->worker_id == 0) return false;
    if (desk_ask_all_zero(event->job_id, ASSIST_ID_BYTES)) return false;
    return desk_ask_all_zero(event->reserved, sizeof event->reserved);
}

static void desk_ask_store_lease(desk_ask_state *state, uint32_t slot, const assist_job_claimed *event) {
    memcpy(state->leases[slot].job_id, event->job_id, ASSIST_ID_BYTES);
    state->leases[slot].lease_seq = event->lease_seq;
    state->leases[slot].lease_end_utc = event->lease_end_utc;
    state->leases[slot].worker_id = event->worker_id;
    state->leases[slot].used = 1u;
    state->lease_count += 1u;
    if (event->lease_seq > state->next_lease_seq) state->next_lease_seq = event->lease_seq;
}

void desk_ask_state_on_job_claimed(void *raw_state, const ev_head *head, const assist_job_claimed *event) {
    desk_ask_state *state = raw_state;
    uint32_t slot;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (!desk_ask_claimed_valid(event)) { desk_ask_bump_unapplied(state); return; }
    if (desk_ask_find_lease_by_job(state, event->job_id) != DESK_ASK_NO_SLOT) {
        desk_ask_bump_unapplied(state);
        return;
    }
    slot = desk_ask_find_free_lease(state);
    if (slot == DESK_ASK_NO_SLOT) { desk_ask_bump_unapplied(state); return; }
    desk_ask_store_lease(state, slot, event);
}

static bool desk_ask_renewed_valid(const assist_lease_renewed *event) {
    if (event->lease_seq == 0 || event->lease_seq > (uint64_t)INT64_MAX || event->worker_id == 0) return false;
    return desk_ask_all_zero(event->reserved, sizeof event->reserved);
}

void desk_ask_state_on_lease_renewed(void *raw_state, const ev_head *head, const assist_lease_renewed *event) {
    desk_ask_state *state = raw_state;
    uint32_t slot;
    desk_ask_lease *lease;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (!desk_ask_renewed_valid(event)) { desk_ask_bump_unapplied(state); return; }
    slot = desk_ask_find_lease_by_job(state, event->job_id);
    if (slot == DESK_ASK_NO_SLOT) { desk_ask_bump_unapplied(state); return; }
    lease = &state->leases[slot];
    if (lease->lease_seq != event->lease_seq || lease->worker_id != event->worker_id ||
        event->lease_end_utc < lease->lease_end_utc) {
        desk_ask_bump_unapplied(state);
        return;
    }
    lease->lease_end_utc = event->lease_end_utc;
}

static bool desk_ask_expired_valid(const assist_lease_expired *event) {
    if (event->lease_seq == 0 || event->lease_seq > (uint64_t)INT64_MAX || event->worker_id == 0) return false;
    if (desk_ask_all_zero(event->job_id, ASSIST_ID_BYTES)) return false;
    if (event->channel == 0 || event->channel > ASSIST_CHANNELS_MAX) return false;
    return desk_ask_all_zero(event->reserved, sizeof event->reserved);
}

void desk_ask_state_on_lease_expired(void *raw_state, const ev_head *head, const assist_lease_expired *event) {
    desk_ask_state *state = raw_state;
    uint32_t slot;
    desk_ask_history item = {0};
    (void)head;
    if (state == NULL || event == NULL) return;
    if (!desk_ask_expired_valid(event)) { desk_ask_bump_unapplied(state); return; }
    slot = desk_ask_find_lease_by_job(state, event->job_id);
    if (slot != DESK_ASK_NO_SLOT && state->leases[slot].lease_seq == event->lease_seq &&
        state->leases[slot].worker_id == event->worker_id) {
        desk_ask_close_lease(state, slot);
    }
    memcpy(item.job_id, event->job_id, ASSIST_ID_BYTES);
    item.lease_seq = event->lease_seq;
    item.worker_id = event->worker_id;
    item.state = DESK_ASK_HIST_EXPIRED;
    desk_ask_store_history(state, &item);
}

static bool desk_ask_reported_stop_valid(const assist_job_reported *event) {
    if (event->result == ASSIST_RESULT_STOPPED) {
        return event->stop_reason >= ASSIST_STOP_PLAYBOOK && event->stop_reason <= ASSIST_STOP_IO;
    }
    return event->stop_reason == ASSIST_STOP_NONE;
}

static bool desk_ask_reported_meta_valid(const assist_job_reported *event) {
    if (event->lease_seq == 0 || event->lease_seq > (uint64_t)INT64_MAX || event->worker_id == 0) return false;
    if (desk_ask_all_zero(event->job_id, ASSIST_ID_BYTES)) return false;
    if (event->channel == 0 || event->channel > ASSIST_CHANNELS_MAX) return false;
    if (event->result < ASSIST_RESULT_LIVE || event->result > ASSIST_RESULT_STOPPED) return false;
    return event->submitted <= 1u && event->evidence_count <= ASSIST_EVIDENCE_MAX;
}

static bool desk_ask_reported_valid(const assist_job_reported *event, ev_bytes tail) {
    uint32_t expected_ev = (uint32_t)event->evidence_count * ASSIST_HASH_BYTES;
    if (!desk_ask_reported_meta_valid(event) || !desk_ask_reported_stop_valid(event)) return false;
    if (event->result != ASSIST_RESULT_LIVE && event->url_bytes != 0) return false;
    if (!desk_ask_all_zero(event->reserved, sizeof event->reserved)) return false;
    if (event->evidence_bytes != expected_ev || event->url_bytes > ASSIST_URL_MAX) return false;
    return tail.len == expected_ev + (uint32_t)event->url_bytes;
}

void desk_ask_state_on_job_reported(void *raw_state, const ev_head *head, const assist_job_reported *event,
                                    ev_bytes tail) {
    desk_ask_state *state = raw_state;
    uint32_t slot;
    desk_ask_history item = {0};
    (void)head;
    if (state == NULL || event == NULL) return;
    if (!desk_ask_reported_valid(event, tail)) { desk_ask_bump_unapplied(state); return; }
    slot = desk_ask_find_lease_by_job(state, event->job_id);
    if (slot != DESK_ASK_NO_SLOT && state->leases[slot].lease_seq == event->lease_seq &&
        state->leases[slot].worker_id == event->worker_id) {
        desk_ask_close_lease(state, slot);
    }
    memcpy(item.job_id, event->job_id, ASSIST_ID_BYTES);
    item.lease_seq = event->lease_seq;
    item.worker_id = event->worker_id;
    item.state = DESK_ASK_HIST_REPORTED;
    desk_ask_store_history(state, &item);
}

void desk_ask_state_on_desk_audited(void *raw_state, const ev_head *head, const assist_desk_audited *event) {
    desk_ask_state *state = raw_state;
    uint32_t slot;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (event->action > ASSIST_DESK_TOOL_UNKNOWN || event->caller > CALL_CALLER_LOGGED ||
        event->outcome < ASSIST_AUDIT_ALLOWED || event->outcome > ASSIST_AUDIT_INVALID ||
        event->reason > ASSIST_AUDIT_REASON_MAX) {
        desk_ask_bump_unapplied(state);
        return;
    }
    slot = state->audit_head % DESK_ASK_AUDIT_CAP;
    state->audits[slot] = *event;
    state->audit_head = (slot + 1u) % DESK_ASK_AUDIT_CAP;
    if (state->audit_count < DESK_ASK_AUDIT_CAP) state->audit_count += 1u;
    if (state->audit_total < UINT32_MAX) state->audit_total += 1u;
}

void desk_ask_state_on_desk_blob_audited(void *raw_state, const ev_head *head,
                                         const assist_desk_blob_audited *event) {
    desk_ask_state *state = raw_state;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (event->action != ASSIST_DESK_BLOB_ACTION || event->caller > CALL_CALLER_LOGGED ||
        event->outcome < ASSIST_AUDIT_ALLOWED || event->outcome > ASSIST_AUDIT_INVALID ||
        event->reason > ASSIST_AUDIT_REASON_MAX) {
        desk_ask_bump_unapplied(state);
    }
}

void desk_ask_state_on_clock_tick(void *raw_state, const ev_head *head, const clock_tick *event) {
    desk_ask_state *state = raw_state;
    (void)head;
    (void)event;
    if (state != NULL) state->wake_s = 0;
}

void desk_ask_state_on_clock_wake(void *raw_state, const ev_head *head, const clock_wake *event) {
    desk_ask_state *state = raw_state;
    (void)head;
    if (state != NULL && event != NULL) state->wake_s = clockwake_fold(state->wake_s, event);
}

static bool desk_ask_fold_pair(desk_ask_state *state, const ev_head *head, const void *bytes) {
    if (head->kind == ASSIST_DESK_CALLER_SET && head->len == sizeof(assist_desk_caller_set)) {
        assist_desk_caller_set event; memcpy(&event, bytes, sizeof event);
        desk_ask_state_on_desk_caller_set(state, head, &event); return true;
    }
    if (head->kind == ASSIST_DESK_SITE_SET && head->len == sizeof(assist_desk_site_set)) {
        assist_desk_site_set event; memcpy(&event, bytes, sizeof event);
        desk_ask_state_on_desk_site_set(state, head, &event); return true;
    }
    if (head->kind == ASSIST_DESK_LEASE_MINUTES_SET && head->len == sizeof(assist_desk_lease_minutes_set)) {
        assist_desk_lease_minutes_set event; memcpy(&event, bytes, sizeof event);
        desk_ask_state_on_desk_lease_minutes_set(state, head, &event); return true;
    }
    return false;
}

static bool desk_ask_fold_lease_event(desk_ask_state *state, const ev_head *head, const void *bytes) {
    if (head->kind == ASSIST_JOB_CLAIMED && head->len == sizeof(assist_job_claimed)) {
        assist_job_claimed event; memcpy(&event, bytes, sizeof event);
        desk_ask_state_on_job_claimed(state, head, &event); return true;
    }
    if (head->kind == ASSIST_LEASE_RENEWED && head->len == sizeof(assist_lease_renewed)) {
        assist_lease_renewed event; memcpy(&event, bytes, sizeof event);
        desk_ask_state_on_lease_renewed(state, head, &event); return true;
    }
    if (head->kind == ASSIST_LEASE_EXPIRED && head->len == sizeof(assist_lease_expired)) {
        assist_lease_expired event; memcpy(&event, bytes, sizeof event);
        desk_ask_state_on_lease_expired(state, head, &event); return true;
    }
    return false;
}

static bool desk_ask_fold_tail_event(desk_ask_state *state, const ev_head *head, const unsigned char *bytes) {
    if (head->kind == ASSIST_DESK_AUDITED && head->len == sizeof(assist_desk_audited)) {
        assist_desk_audited event; memcpy(&event, bytes, sizeof event);
        desk_ask_state_on_desk_audited(state, head, &event); return true;
    }
    if (head->kind == ASSIST_DESK_BLOB_AUDITED && head->len == sizeof(assist_desk_blob_audited)) {
        assist_desk_blob_audited event; memcpy(&event, bytes, sizeof event);
        desk_ask_state_on_desk_blob_audited(state, head, &event); return true;
    }
    if (head->kind == ASSIST_JOB_REPORTED && head->len >= ASSIST_JOB_REPORTED_BYTES &&
        head->len <= ASSIST_JOB_REPORTED_BYTES + ASSIST_REPORT_TAIL_MAX) {
        assist_job_reported event;
        ev_bytes tail = {.bytes = bytes + ASSIST_JOB_REPORTED_BYTES, .len = head->len - ASSIST_JOB_REPORTED_BYTES};
        memcpy(&event, bytes, sizeof event);
        desk_ask_state_on_job_reported(state, head, &event, tail); return true;
    }
    return false;
}

bool desk_ask_fold(desk_ask_state *state, const ev_head *head, const void *payload) {
    const unsigned char *bytes = payload;
    if (state == NULL || head == NULL || (head->len > 0 && bytes == NULL)) return false;
    if (desk_ask_fold_pair(state, head, bytes) || desk_ask_fold_lease_event(state, head, bytes)) return true;
    if (desk_ask_fold_tail_event(state, head, bytes)) return true;
    desk_ask_bump_unapplied(state);
    return false;
}

bool desk_ask_caller_allowed(const desk_ask_state *state, uint32_t person) {
    uint32_t slot;
    if (state == NULL || person == 0) return false;
    slot = desk_ask_find_caller(state, person);
    return slot != DESK_ASK_NO_SLOT && state->callers[slot].enabled == 1u;
}

uint32_t desk_ask_caller_count(const desk_ask_state *state) {
    uint32_t total = 0;
    if (state == NULL) return 0;
    for (uint32_t idx = 0; idx < DESK_ASK_CALLERS_CAP; idx++) {
        if (state->callers[idx].used != 0 && state->callers[idx].enabled == 1u) total += 1u;
    }
    return total;
}

uint32_t desk_ask_lease_minutes(const desk_ask_state *state) {
    return desk_ask_effective_lease_minutes(state);
}

uint32_t desk_ask_active_lease_count(const desk_ask_state *state) {
    uint32_t total = 0;
    if (state == NULL) return 0;
    for (uint32_t idx = 0; idx < DESK_ASK_LEASES_CAP; idx++) {
        if (state->leases[idx].used != 0) total += 1u;
    }
    return total;
}

uint32_t desk_ask_audit_total(const desk_ask_state *state) {
    return state == NULL ? 0 : state->audit_total;
}

const assist_desk_audited *desk_ask_audit_last(const desk_ask_state *state) {
    uint32_t slot;
    if (state == NULL || state->audit_count == 0) return NULL;
    slot = (state->audit_head + DESK_ASK_AUDIT_CAP - 1u) % DESK_ASK_AUDIT_CAP;
    return &state->audits[slot];
}

uint32_t desk_ask_unapplied_count(const desk_ask_state *state) {
    return state == NULL ? 0 : state->unapplied;
}
