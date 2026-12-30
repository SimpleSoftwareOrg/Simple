#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/assist/desk_jobs/src/desk_jobs_internal.h"

enum { EMITS_JOB_AND_PUBLICATION = 2 };

typedef struct desk_claim_ctx {
    const desk_jobs_state *state;
    const desk_claim_req *request;
    uint32_t slot;
    uint32_t reserved;
} desk_claim_ctx;

static bool emit_playbook_event(desk_jobs_outcome *outcome, const desk_playbook_req *request) {
    assist_playbook_set event;
    uint32_t fixed = desk_u32_of_size(sizeof event);
    memset(&event, 0, sizeof event);
    memcpy(event.playbook_hash, request->playbook_hash, ASSIST_HASH_BYTES);
    event.channel = request->channel;
    event.name_bytes = request->name_bytes;
    outcome->emits[0].kind = ASSIST_PLAYBOOK_SET;
    outcome->emits[0].len = fixed + (uint32_t)request->name_bytes;
    memcpy(outcome->emits[0].payload, &event, sizeof event);
    memcpy(outcome->emits[0].payload + fixed, request->playbook_name, request->name_bytes);
    outcome->emit_count = 1;
    outcome->status = DESK_OUTCOME_ACCEPTED;
    return true;
}

bool desk_jobs_set_playbook(const desk_jobs_state *state, const desk_playbook_req *request,
                            desk_jobs_outcome *outcome) {
    uint8_t zero[ASSIST_ID_BYTES] = {0};
    if (outcome == NULL) return false;
    desk_clear_outcome(outcome);
    if (state == NULL || request == NULL) return desk_emit_reject(outcome, zero, ASSIST_REJECTED_BAD_FIELD);
    if (request->channel == 0 || request->channel > ASSIST_CHANNELS_MAX) {
        return desk_emit_reject(outcome, zero, ASSIST_REJECTED_BAD_CHANNEL);
    }
    if (!desk_playbook_name_valid(request->playbook_name, request->name_bytes) ||
        desk_all_zero(request->playbook_hash, ASSIST_HASH_BYTES)) {
        return desk_emit_reject(outcome, zero, ASSIST_REJECTED_BAD_FIELD);
    }
    return emit_playbook_event(outcome, request);
}

static uint8_t check_open_scalars(const desk_open_req *request) {
    if (request->due.mode != EDITORIAL_MODE_DESK) return ASSIST_REJECTED_BAD_MODE;
    if (request->due.channel == 0 || request->due.channel > ASSIST_CHANNELS_MAX) return ASSIST_REJECTED_BAD_CHANNEL;
    if (request->due.revision == 0 || request->due.attempt > ASSIST_ATTEMPTS_MAX) return ASSIST_REJECTED_BAD_FIELD;
    return 0;
}

static uint8_t check_open_fields(const desk_open_req *request, uint8_t pub_id[ASSIST_ID_BYTES]) {
    uint8_t expected[ASSIST_ID_BYTES];
    uint8_t scalar = check_open_scalars(request);
    if (scalar != 0) return scalar;
    if (desk_all_zero(request->due.post_id, ASSIST_ID_BYTES) ||
        desk_all_zero(request->approval_hash, ASSIST_HASH_BYTES)) {
        return ASSIST_REJECTED_BAD_FIELD;
    }
    if (!desk_jobs_pub_key(request->due.post_id, request->due.revision, request->due.channel, expected)) {
        return ASSIST_REJECTED_BAD_FIELD;
    }
    if (!desk_all_zero(request->due.pub_id, ASSIST_ID_BYTES) &&
        memcmp(request->due.pub_id, expected, ASSIST_ID_BYTES) != 0) {
        return ASSIST_REJECTED_BAD_FIELD;
    }
    memcpy(pub_id, expected, ASSIST_ID_BYTES);
    return 0;
}

static bool fill_opened_event(const desk_open_req *request, const uint8_t pub_id[ASSIST_ID_BYTES],
                              const desk_playbook_slot *slot, desk_jobs_outcome *outcome) {
    assist_job_opened opened;
    memset(&opened, 0, sizeof opened);
    if (!desk_jobs_job_key(pub_id, opened.job_id)) return desk_emit_reject(outcome, pub_id, ASSIST_REJECTED_BAD_FIELD);
    memcpy(opened.pub_id, pub_id, ASSIST_ID_BYTES);
    memcpy(opened.post_id, request->due.post_id, ASSIST_ID_BYTES);
    opened.due_utc = request->due.due_utc;
    opened.revision = request->due.revision;
    opened.attempt = request->due.attempt;
    opened.channel = request->due.channel;
    opened.playbook_name_bytes = slot->name_bytes;
    memcpy(opened.approval_hash, request->approval_hash, ASSIST_HASH_BYTES);
    memcpy(opened.playbook_hash, slot->playbook_hash, ASSIST_HASH_BYTES);
    memcpy(opened.playbook_name, slot->playbook_name, slot->name_bytes);
    outcome->status = DESK_OUTCOME_ACCEPTED;
    return desk_emit_fixed(outcome, ASSIST_JOB_OPENED, &opened, sizeof opened);
}

static bool job_already_seen(const desk_jobs_state *state, const uint8_t pub_id[ASSIST_ID_BYTES]) {
    return desk_find_open_by_pub(state, pub_id) != DESK_NO_SLOT ||
           desk_find_evidence_by_pub(state, pub_id) != DESK_NO_SLOT;
}

bool desk_jobs_open(const desk_jobs_state *state, const desk_open_req *request, desk_jobs_outcome *outcome) {
    uint8_t pub_id[ASSIST_ID_BYTES] = {0};
    uint8_t reason;
    const desk_playbook_slot *slot;
    if (outcome == NULL) return false;
    desk_clear_outcome(outcome);
    if (state == NULL || request == NULL) return desk_emit_reject(outcome, pub_id, ASSIST_REJECTED_BAD_FIELD);
    reason = check_open_fields(request, pub_id);
    if (reason != 0) return desk_emit_reject(outcome, pub_id, reason);
    if (job_already_seen(state, pub_id)) {
        outcome->status = DESK_OUTCOME_IGNORED;
        return true;
    }
    slot = &state->playbooks[request->due.channel - 1u];
    if (slot->present != 1u) return desk_emit_reject(outcome, pub_id, ASSIST_REJECTED_NO_PLAYBOOK);
    if (desk_safe_open_count(state) >= DESK_JOBS_OPEN_CAP) {
        return desk_emit_reject(outcome, pub_id, ASSIST_REJECTED_FULL);
    }
    return fill_opened_event(request, pub_id, slot, outcome);
}

static bool emit_claim_events(const desk_open_job *job, uint64_t lease_seq, int64_t lease_end_utc,
                              desk_jobs_outcome *outcome) {
    assist_job_claimed claimed;
    editorial_pub_in_flight flight;
    memset(&claimed, 0, sizeof claimed);
    memset(&flight, 0, sizeof flight);
    memcpy(claimed.job_id, job->job_id, ASSIST_ID_BYTES);
    claimed.lease_seq = lease_seq;
    claimed.lease_end_utc = lease_end_utc;
    claimed.worker_id = job->worker_id;
    memcpy(flight.pub_id, job->pub_id, ASSIST_ID_BYTES);
    flight.call_seq = lease_seq;
    flight.deadline_utc = lease_end_utc;
    flight.attempt = job->attempt == 0 ? 1u : job->attempt;
    flight.channel = job->channel;
    flight.actor = EDITORIAL_FLIGHT_ACTOR_WORKER;
    outcome->status = DESK_OUTCOME_ACCEPTED;
    return desk_emit_fixed(outcome, ASSIST_JOB_CLAIMED, &claimed, sizeof claimed) &&
           desk_emit_fixed(outcome, EDITORIAL_PUB_IN_FLIGHT, &flight, sizeof flight);
}

static bool finish_claim(const desk_claim_ctx *context, desk_job_claim_view *claim, desk_jobs_outcome *outcome) {
    desk_open_job job = context->state->open_jobs[context->slot];
    int64_t lease_seconds = (int64_t)desk_safe_lease_minutes(context->state) * DESK_SECONDS_PER_MINUTE;
    uint64_t lease_seq = context->state->next_lease_seq + 1u;
    int64_t lease_end_utc;
    if (context->state->next_lease_seq >= (uint64_t)INT64_MAX) {
        return desk_emit_reject(outcome, job.job_id, ASSIST_REJECTED_FULL);
    }
    if (context->request->now_utc > INT64_MAX - lease_seconds) {
        return desk_emit_reject(outcome, job.job_id, ASSIST_REJECTED_BAD_FIELD);
    }
    lease_end_utc = context->request->now_utc + lease_seconds;
    job.worker_id = context->request->caller_id;
    if (!emit_claim_events(&job, lease_seq, lease_end_utc, outcome)) return false;
    if (claim != NULL) desk_fill_claim_view(&job, lease_seq, lease_end_utc, claim);
    return true;
}

bool desk_jobs_claim(const desk_jobs_state *state, const desk_claim_req *request, desk_job_claim_view *claim,
                     desk_jobs_outcome *outcome) {
    desk_claim_ctx context;
    if (outcome == NULL) return false;
    desk_clear_outcome(outcome);
    if (claim != NULL) memset(claim, 0, sizeof *claim);
    if (state == NULL || request == NULL) return desk_emit_reject(outcome, NULL, ASSIST_REJECTED_BAD_FIELD);
    if (!desk_caller_allowed(state, request->caller_id)) {
        return desk_emit_reject(outcome, request->job_id, ASSIST_REJECTED_UNAUTHORIZED);
    }
    context.state = state;
    context.request = request;
    context.reserved = 0;
    context.slot = desk_all_zero(request->job_id, ASSIST_ID_BYTES) ? desk_find_oldest_unclaimed(state)
                                                                   : desk_find_open_by_job(state, request->job_id);
    if (context.slot == DESK_NO_SLOT) return desk_emit_reject(outcome, request->job_id, ASSIST_REJECTED_NOT_FOUND);
    if (state->open_jobs[context.slot].state == DESK_JOB_CLAIMED) {
        return desk_emit_reject(outcome, state->open_jobs[context.slot].job_id, ASSIST_REJECTED_ALREADY_CLAIMED);
    }
    return finish_claim(&context, claim, outcome);
}

static bool emit_expired_events(const desk_open_job *job, int64_t now_utc, desk_jobs_outcome *outcome) {
    assist_lease_expired expired = {.lease_seq = job->lease_seq, .expired_utc = now_utc,
                                    .worker_id = job->worker_id, .channel = job->channel};
    editorial_pub_unknown unknown = {.call_seq = job->lease_seq, .next_check_utc = now_utc,
                                     .channel = job->channel, .reason = EDITORIAL_UNKNOWN_LEASE_EXPIRED};
    desk_clear_outcome(outcome);
    memcpy(expired.job_id, job->job_id, ASSIST_ID_BYTES);
    memcpy(expired.pub_id, job->pub_id, ASSIST_ID_BYTES);
    memcpy(unknown.pub_id, job->pub_id, ASSIST_ID_BYTES);
    outcome->status = DESK_OUTCOME_ACCEPTED;
    return desk_emit_fixed(outcome, ASSIST_LEASE_EXPIRED, &expired, sizeof expired) &&
           desk_emit_fixed(outcome, EDITORIAL_PUB_UNKNOWN, &unknown, sizeof unknown);
}

size_t desk_jobs_tick(const desk_jobs_state *state, int64_t now_utc, desk_tick_out *ticks) {
    size_t written = 0;
    if (ticks != NULL) ticks->count = 0;
    if (state == NULL || ticks == NULL || ticks->items == NULL) return 0;
    for (uint32_t slot = 0; slot < DESK_JOBS_OPEN_CAP && written < ticks->cap; slot++) {
        const desk_open_job *job = &state->open_jobs[slot];
        if (job->state != DESK_JOB_CLAIMED || now_utc < job->lease_end_utc) continue;
        if (emit_expired_events(job, now_utc, &ticks->items[written])) written += 1;
    }
    ticks->count = written;
    return written;
}

static uint8_t check_report_stopped(const desk_report_req *request) {
    if (request->stop_reason < ASSIST_STOP_PLAYBOOK || request->stop_reason > ASSIST_STOP_IO) {
        return ASSIST_REJECTED_BAD_FIELD;
    }
    return request->url_bytes == 0 ? 0 : ASSIST_REJECTED_BAD_FIELD;
}

static uint8_t check_report_fields(const desk_report_req *request) {
    if (request->result < ASSIST_RESULT_LIVE || request->result > ASSIST_RESULT_STOPPED) return ASSIST_REJECTED_BAD_FIELD;
    if (request->submitted > 1u || request->evidence_count > ASSIST_EVIDENCE_MAX) return ASSIST_REJECTED_BAD_FIELD;
    if (request->result == ASSIST_RESULT_STOPPED) return check_report_stopped(request);
    if (request->stop_reason != ASSIST_STOP_NONE) return ASSIST_REJECTED_BAD_FIELD;
    if (request->result != ASSIST_RESULT_LIVE && request->url_bytes != 0) return ASSIST_REJECTED_BAD_FIELD;
    return desk_url_valid(request->url, request->url_bytes) ? 0 : ASSIST_REJECTED_BAD_FIELD;
}

static uint8_t check_report_lease(const desk_jobs_state *state, const desk_report_req *request, uint32_t *out_slot) {
    uint32_t slot;
    const desk_open_job *job;
    if (!desk_caller_allowed(state, request->caller_id)) return ASSIST_REJECTED_UNAUTHORIZED;
    slot = desk_find_open_by_job(state, request->job_id);
    if (slot == DESK_NO_SLOT) return ASSIST_REJECTED_NOT_FOUND;
    job = &state->open_jobs[slot];
    if (job->state != DESK_JOB_CLAIMED) return ASSIST_REJECTED_BAD_STATE;
    if (job->worker_id != request->caller_id) return ASSIST_REJECTED_WRONG_WORKER;
    if (job->lease_seq != request->lease_seq) return ASSIST_REJECTED_WRONG_LEASE;
    if (request->now_utc >= job->lease_end_utc) return ASSIST_REJECTED_LEASE_EXPIRED;
    *out_slot = slot;
    return 0;
}

static void fill_reported_head(const desk_open_job *job, const desk_report_req *request,
                               assist_job_reported *reported) {
    size_t evidence_bytes = (size_t)request->evidence_count * ASSIST_HASH_BYTES;
    memset(reported, 0, sizeof *reported);
    memcpy(reported->job_id, job->job_id, ASSIST_ID_BYTES);
    memcpy(reported->pub_id, job->pub_id, ASSIST_ID_BYTES);
    reported->lease_seq = job->lease_seq;
    reported->worker_id = request->caller_id;
    reported->evidence_bytes = desk_u16_of_size(evidence_bytes);
    reported->url_bytes = request->url_bytes;
    reported->channel = job->channel;
    reported->result = request->result;
    reported->stop_reason = request->stop_reason;
    reported->submitted = request->submitted;
    reported->evidence_count = request->evidence_count;
}

static bool emit_report_event(const desk_open_job *job, const desk_report_req *request, desk_jobs_outcome *outcome) {
    assist_job_reported reported;
    uint32_t fixed = desk_u32_of_size(sizeof reported);
    uint32_t evidence_bytes = (uint32_t)request->evidence_count * ASSIST_HASH_BYTES;
    unsigned char *dest = outcome->emits[0].payload;
    fill_reported_head(job, request, &reported);
    memcpy(dest, &reported, sizeof reported);
    for (uint8_t idx = 0; idx < request->evidence_count && idx < ASSIST_EVIDENCE_MAX; idx++) {
        memcpy(dest + fixed + (size_t)idx * ASSIST_HASH_BYTES, request->evidence_hashes[idx], ASSIST_HASH_BYTES);
    }
    if (request->url_bytes > 0) memcpy(dest + fixed + evidence_bytes, request->url, request->url_bytes);
    outcome->emits[0].kind = ASSIST_JOB_REPORTED;
    outcome->emits[0].len = fixed + evidence_bytes + (uint32_t)request->url_bytes;
    outcome->emit_count = 1;
    return true;
}

static bool emit_stopped_failed(const desk_open_job *job, const char *text, uint16_t text_len,
                                desk_jobs_outcome *outcome) {
    editorial_pub_failed failed;
    uint32_t fixed = desk_u32_of_size(sizeof failed);
    unsigned char *dest = outcome->emits[1].payload;
    memset(&failed, 0, sizeof failed);
    memcpy(failed.pub_id, job->pub_id, ASSIST_ID_BYTES);
    failed.error_bytes = text_len;
    failed.channel = job->channel;
    failed.actor = EDITORIAL_PUB_ACTOR_SYSTEM;
    failed.retryable = 1;
    memcpy(dest, &failed, sizeof failed);
    memcpy(dest + fixed, text, text_len);
    outcome->emits[1].kind = EDITORIAL_PUB_FAILED;
    outcome->emits[1].len = fixed + (uint32_t)text_len;
    outcome->emit_count = EMITS_JOB_AND_PUBLICATION;
    return true;
}

static bool emit_stopped_wait(const desk_open_job *job, const desk_report_req *request, desk_jobs_outcome *outcome) {
    const char *text = desk_jobs_stop_reason_text(request->stop_reason);
    uint16_t text_len = desk_u16_of_size(strlen(text));
    editorial_pub_waits_person wait;
    uint32_t fixed = desk_u32_of_size(sizeof wait);
    unsigned char *dest = outcome->emits[1].payload;
    memset(&wait, 0, sizeof wait);
    memcpy(wait.pub_id, job->pub_id, ASSIST_ID_BYTES);
    wait.call_seq = job->lease_seq;
    wait.note_bytes = text_len;
    wait.channel = job->channel;
    wait.reason = desk_wait_reason_of_stop(request->stop_reason);
    memcpy(dest, &wait, sizeof wait);
    memcpy(dest + fixed, text, text_len);
    outcome->emits[1].kind = EDITORIAL_PUB_WAITS_PERSON;
    outcome->emits[1].len = fixed + (uint32_t)text_len;
    outcome->emit_count = EMITS_JOB_AND_PUBLICATION;
    return true;
}

static bool emit_live_pub(const desk_open_job *job, const desk_report_req *request, desk_jobs_outcome *outcome) {
    editorial_pub_live live;
    uint32_t fixed = desk_u32_of_size(sizeof live);
    unsigned char *dest = outcome->emits[1].payload;
    memset(&live, 0, sizeof live);
    memcpy(live.pub_id, job->pub_id, ASSIST_ID_BYTES);
    live.live_utc = request->now_utc;
    live.url_bytes = request->url_bytes;
    live.channel = job->channel;
    live.actor = EDITORIAL_PUB_ACTOR_WORKER;
    live.confirmed = request->evidence_count > 0 ? 1u : 0u;
    memcpy(dest, &live, sizeof live);
    if (request->url_bytes > 0) memcpy(dest + fixed, request->url, request->url_bytes);
    outcome->emits[1].kind = EDITORIAL_PUB_LIVE;
    outcome->emits[1].len = fixed + (uint32_t)request->url_bytes;
    outcome->emit_count = EMITS_JOB_AND_PUBLICATION;
    return true;
}

static bool emit_failed_or_unknown(const desk_open_job *job, const desk_report_req *request,
                                   desk_jobs_outcome *outcome) {
    if (request->result == ASSIST_RESULT_FAILED) {
        editorial_pub_failed failed;
        memset(&failed, 0, sizeof failed);
        memcpy(failed.pub_id, job->pub_id, ASSIST_ID_BYTES);
        failed.channel = job->channel;
        failed.actor = EDITORIAL_PUB_ACTOR_WORKER;
        failed.retryable = request->submitted == 0 ? 1u : 0;
        return desk_emit_fixed(outcome, EDITORIAL_PUB_FAILED, &failed, sizeof failed);
    }
    editorial_pub_unknown unknown;
    memset(&unknown, 0, sizeof unknown);
    memcpy(unknown.pub_id, job->pub_id, ASSIST_ID_BYTES);
    unknown.call_seq = job->lease_seq;
    unknown.next_check_utc = request->now_utc;
    unknown.channel = job->channel;
    unknown.reason = EDITORIAL_UNKNOWN_LOST;
    return desk_emit_fixed(outcome, EDITORIAL_PUB_UNKNOWN, &unknown, sizeof unknown);
}

static bool emit_pub_for_report(const desk_open_job *job, const desk_report_req *request, desk_jobs_outcome *outcome) {
    if (request->result == ASSIST_RESULT_STOPPED) {
        const char *text = desk_jobs_stop_reason_text(request->stop_reason);
        if (request->submitted == 0) return emit_stopped_failed(job, text, desk_u16_of_size(strlen(text)), outcome);
        return emit_stopped_wait(job, request, outcome);
    }
    if (request->result == ASSIST_RESULT_LIVE) return emit_live_pub(job, request, outcome);
    return emit_failed_or_unknown(job, request, outcome);
}

bool desk_jobs_report(const desk_jobs_state *state, const desk_report_req *request, desk_jobs_outcome *outcome) {
    uint32_t slot = DESK_NO_SLOT;
    uint8_t reason;
    const desk_open_job *job;
    if (outcome == NULL) return false;
    desk_clear_outcome(outcome);
    if (state == NULL || request == NULL) return desk_emit_reject(outcome, NULL, ASSIST_REJECTED_BAD_FIELD);
    reason = check_report_lease(state, request, &slot);
    if (reason != 0) return desk_emit_reject(outcome, request->job_id, reason);
    reason = check_report_fields(request);
    if (reason != 0) return desk_emit_reject(outcome, request->job_id, reason);
    job = &state->open_jobs[slot];
    outcome->status = DESK_OUTCOME_ACCEPTED;
    return emit_report_event(job, request, outcome) && emit_pub_for_report(job, request, outcome);
}
