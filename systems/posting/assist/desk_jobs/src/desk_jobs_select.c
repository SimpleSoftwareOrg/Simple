#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/assist/desk_jobs/src/desk_jobs_internal.h"

uint32_t desk_safe_open_count(const desk_jobs_state *state) {
    uint32_t count = 0;
    if (state == NULL) return 0;
    for (uint32_t slot = 0; slot < DESK_JOBS_OPEN_CAP; slot++) {
        uint8_t status = state->open_jobs[slot].state;
        if (status == DESK_JOB_UNCLAIMED || status == DESK_JOB_CLAIMED) count += 1;
    }
    return count;
}

uint32_t desk_safe_lease_minutes(const desk_jobs_state *state) {
    if (state == NULL || state->lease_minutes < DESK_LEASE_MINUTES_MIN ||
        state->lease_minutes > DESK_LEASE_MINUTES_MAX) {
        return DESK_LEASE_MINUTES_DEFAULT;
    }
    return state->lease_minutes;
}

uint32_t desk_find_free_open_slot(const desk_jobs_state *state) {
    if (state == NULL) return DESK_NO_SLOT;
    for (uint32_t slot = 0; slot < DESK_JOBS_OPEN_CAP; slot++) {
        if (state->open_jobs[slot].state == DESK_JOB_EMPTY) return slot;
    }
    return DESK_NO_SLOT;
}

uint32_t desk_find_open_by_job(const desk_jobs_state *state, const uint8_t job_id[ASSIST_ID_BYTES]) {
    if (state == NULL || job_id == NULL) return DESK_NO_SLOT;
    for (uint32_t slot = 0; slot < DESK_JOBS_OPEN_CAP; slot++) {
        uint8_t status = state->open_jobs[slot].state;
        if (status != DESK_JOB_UNCLAIMED && status != DESK_JOB_CLAIMED) continue;
        if (memcmp(state->open_jobs[slot].job_id, job_id, ASSIST_ID_BYTES) == 0) return slot;
    }
    return DESK_NO_SLOT;
}

uint32_t desk_find_open_by_pub(const desk_jobs_state *state, const uint8_t pub_id[ASSIST_ID_BYTES]) {
    if (state == NULL || pub_id == NULL) return DESK_NO_SLOT;
    for (uint32_t slot = 0; slot < DESK_JOBS_OPEN_CAP; slot++) {
        uint8_t status = state->open_jobs[slot].state;
        if (status != DESK_JOB_UNCLAIMED && status != DESK_JOB_CLAIMED) continue;
        if (memcmp(state->open_jobs[slot].pub_id, pub_id, ASSIST_ID_BYTES) == 0) return slot;
    }
    return DESK_NO_SLOT;
}

uint32_t desk_find_evidence_by_pub(const desk_jobs_state *state, const uint8_t pub_id[ASSIST_ID_BYTES]) {
    uint32_t limit;
    if (state == NULL || pub_id == NULL) return DESK_NO_SLOT;
    limit = state->evidence_count > DESK_EVIDENCE_CAP ? DESK_EVIDENCE_CAP : state->evidence_count;
    for (uint32_t slot = 0; slot < limit; slot++) {
        uint8_t status = state->evidence[slot].state;
        if (status != DESK_JOB_REPORTED && status != DESK_JOB_EXPIRED) continue;
        if (memcmp(state->evidence[slot].pub_id, pub_id, ASSIST_ID_BYTES) == 0) return slot;
    }
    return DESK_NO_SLOT;
}

static bool job_older(const desk_open_job *left, const desk_open_job *right) {
    if (left->due_utc != right->due_utc) return left->due_utc < right->due_utc;
    if (left->opened_seq != right->opened_seq) return left->opened_seq < right->opened_seq;
    return memcmp(left->job_id, right->job_id, ASSIST_ID_BYTES) < 0;
}

uint32_t desk_find_oldest_unclaimed(const desk_jobs_state *state) {
    uint32_t best = DESK_NO_SLOT;
    if (state == NULL) return DESK_NO_SLOT;
    for (uint32_t slot = 0; slot < DESK_JOBS_OPEN_CAP; slot++) {
        if (state->open_jobs[slot].state != DESK_JOB_UNCLAIMED) continue;
        if (best == DESK_NO_SLOT || job_older(&state->open_jobs[slot], &state->open_jobs[best])) best = slot;
    }
    return best;
}

static void fill_summary(const desk_open_job *job, desk_job_summary *summary) {
    uint8_t name_bytes = job->playbook_name_bytes > ASSIST_PLAYBOOK_NAME_MAX ? ASSIST_PLAYBOOK_NAME_MAX
                                                                             : job->playbook_name_bytes;
    memset(summary, 0, sizeof *summary);
    memcpy(summary->job_id, job->job_id, ASSIST_ID_BYTES);
    memcpy(summary->pub_id, job->pub_id, ASSIST_ID_BYTES);
    memcpy(summary->post_id, job->post_id, ASSIST_ID_BYTES);
    summary->due_utc = job->due_utc;
    summary->opened_seq = job->opened_seq;
    summary->revision = job->revision;
    summary->state = job->state;
    summary->channel = job->channel;
    summary->playbook_name_bytes = name_bytes;
    memcpy(summary->approval_hash, job->approval_hash, ASSIST_HASH_BYTES);
    memcpy(summary->playbook_hash, job->playbook_hash, ASSIST_HASH_BYTES);
    memcpy(summary->playbook_name, job->playbook_name, name_bytes);
}

void desk_fill_claim_view(const desk_open_job *job, uint64_t lease_seq, int64_t lease_end_utc,
                          desk_job_claim_view *claim) {
    uint8_t name_bytes = job->playbook_name_bytes > ASSIST_PLAYBOOK_NAME_MAX ? ASSIST_PLAYBOOK_NAME_MAX
                                                                             : job->playbook_name_bytes;
    memset(claim, 0, sizeof *claim);
    memcpy(claim->job_id, job->job_id, ASSIST_ID_BYTES);
    memcpy(claim->pub_id, job->pub_id, ASSIST_ID_BYTES);
    memcpy(claim->post_id, job->post_id, ASSIST_ID_BYTES);
    claim->lease_seq = lease_seq;
    claim->lease_end_utc = lease_end_utc;
    claim->revision = job->revision;
    claim->channel = job->channel;
    claim->playbook_name_bytes = name_bytes;
    memcpy(claim->approval_hash, job->approval_hash, ASSIST_HASH_BYTES);
    memcpy(claim->playbook_hash, job->playbook_hash, ASSIST_HASH_BYTES);
    memcpy(claim->playbook_name, job->playbook_name, name_bytes);
    claim->text_selector = desk_jobs_text_selector();
}

static void sort_slots(const desk_jobs_state *state, uint32_t slots[DESK_JOBS_OPEN_CAP], size_t count) {
    for (size_t outer = 0; outer < count; outer++) {
        for (size_t inner = outer + 1; inner < count; inner++) {
            if (!job_older(&state->open_jobs[slots[inner]], &state->open_jobs[slots[outer]])) continue;
            uint32_t swap = slots[outer];
            slots[outer] = slots[inner];
            slots[inner] = swap;
        }
    }
}

static bool job_matches(const desk_open_job *job, uint8_t only_state, uint8_t channel) {
    if (job->state != DESK_JOB_UNCLAIMED && job->state != DESK_JOB_CLAIMED) return false;
    if (only_state != 0 && job->state != only_state) return false;
    return channel == 0 || job->channel == channel;
}

static void collect_sorted(const desk_jobs_state *state, uint8_t only_state, uint8_t channel,
                           desk_summary_page *page) {
    uint32_t slots[DESK_JOBS_OPEN_CAP];
    size_t count = 0;
    size_t copied = 0;
    for (uint32_t slot = 0; slot < DESK_JOBS_OPEN_CAP; slot++) {
        if (!job_matches(&state->open_jobs[slot], only_state, channel)) continue;
        slots[count] = slot;
        count += 1;
    }
    sort_slots(state, slots, count);
    page->total = count;
    while (copied < count && page->items != NULL && copied < page->cap) {
        fill_summary(&state->open_jobs[slots[copied]], &page->items[copied]);
        copied += 1;
    }
}

static size_t rows_in(const desk_summary_page *page) {
    if (page->items == NULL) return 0;
    return page->total < page->cap ? page->total : page->cap;
}

uint32_t desk_jobs_open_count(const desk_jobs_state *state) {
    return desk_safe_open_count(state);
}

size_t desk_jobs_open_list(const desk_jobs_state *state, desk_summary_page *page) {
    if (page == NULL) return 0;
    page->total = 0;
    if (state == NULL) return 0;
    collect_sorted(state, 0, 0, page);
    return rows_in(page);
}

uint8_t desk_jobs_due(const desk_jobs_state *state, uint32_t caller_id, desk_summary_page *page) {
    if (page == NULL) return ASSIST_REJECTED_BAD_FIELD;
    page->total = 0;
    if (state == NULL) return ASSIST_REJECTED_BAD_FIELD;
    if (!desk_caller_allowed(state, caller_id)) return ASSIST_REJECTED_UNAUTHORIZED;
    collect_sorted(state, DESK_JOB_UNCLAIMED, 0, page);
    return 0;
}

bool desk_jobs_claim_of(const desk_jobs_state *state, const uint8_t job_id[ASSIST_ID_BYTES],
                        desk_job_claim_view *claim) {
    uint32_t slot;
    const desk_open_job *job;
    if (state == NULL || job_id == NULL || claim == NULL) return false;
    slot = desk_find_open_by_job(state, job_id);
    if (slot == DESK_NO_SLOT || state->open_jobs[slot].state != DESK_JOB_CLAIMED) return false;
    job = &state->open_jobs[slot];
    desk_fill_claim_view(job, job->lease_seq, job->lease_end_utc, claim);
    return true;
}

size_t desk_jobs_for_channel(const desk_jobs_state *state, uint8_t channel, desk_summary_page *page) {
    if (page == NULL) return 0;
    page->total = 0;
    if (state == NULL || channel == 0 || channel > ASSIST_CHANNELS_MAX) return 0;
    collect_sorted(state, 0, channel, page);
    return rows_in(page);
}

static void fill_evidence_view(const desk_evidence_record *record, desk_evidence_view *evidence) {
    uint8_t count = record->count > ASSIST_EVIDENCE_MAX ? ASSIST_EVIDENCE_MAX : record->count;
    memset(evidence, 0, sizeof *evidence);
    memcpy(evidence->pub_id, record->pub_id, ASSIST_ID_BYTES);
    memcpy(evidence->job_id, record->job_id, ASSIST_ID_BYTES);
    evidence->lease_seq = record->lease_seq;
    evidence->count = count;
    evidence->result = record->result;
    evidence->stop_reason = record->stop_reason;
    evidence->channel = record->channel;
    evidence->state = record->state;
    for (uint8_t idx = 0; idx < count; idx++) {
        memcpy(evidence->hashes[idx], record->hashes[idx], ASSIST_HASH_BYTES);
    }
}

bool desk_jobs_evidence_of(const desk_jobs_state *state, const uint8_t pub_id[ASSIST_ID_BYTES],
                           desk_evidence_view *evidence) {
    uint32_t slot;
    if (state == NULL || pub_id == NULL || evidence == NULL) return false;
    slot = desk_find_evidence_by_pub(state, pub_id);
    if (slot == DESK_NO_SLOT) return false;
    fill_evidence_view(&state->evidence[slot], evidence);
    return true;
}

bool desk_jobs_playbook_of(const desk_jobs_state *state, uint8_t channel, desk_playbook_view *playbook) {
    const desk_playbook_slot *slot;
    uint8_t name_bytes;
    if (state == NULL || playbook == NULL || channel == 0 || channel > ASSIST_CHANNELS_MAX) return false;
    slot = &state->playbooks[channel - 1u];
    if (slot->present != 1u) return false;
    name_bytes = slot->name_bytes > ASSIST_PLAYBOOK_NAME_MAX ? ASSIST_PLAYBOOK_NAME_MAX : slot->name_bytes;
    memset(playbook, 0, sizeof *playbook);
    memcpy(playbook->playbook_hash, slot->playbook_hash, ASSIST_HASH_BYTES);
    memcpy(playbook->playbook_name, slot->playbook_name, name_bytes);
    playbook->channel = channel;
    playbook->name_bytes = name_bytes;
    return true;
}
