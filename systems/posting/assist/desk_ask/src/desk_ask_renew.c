#include <string.h>

#include "systems/posting/assist/desk_ask/src/desk_ask_internal.h"

static const char *const DESK_ASK_RENEW_NAMES[] = {"job_id", "lease_seq"};
static const args_keys DESK_ASK_RENEW_KEYS = {.names = DESK_ASK_RENEW_NAMES, .count = 2, .echo = ARGS_ECHO_NONE};
static const args_field DESK_ASK_RENEW_JOB = {.name = "job_id", .missing = "bad", .wrong = "bad"};
static const args_field DESK_ASK_RENEW_LEASE = {.name = "lease_seq", .missing = "bad", .wrong = "bad",
                                                .low = 1, .high = INT64_MAX};

static bool desk_ask_parse_renew(const desk_ask_run *run, uint8_t job_id[ASSIST_ID_BYTES], uint64_t *lease_seq) {
    core_str_t job_hex = {NULL, 0};
    args_known(run->reader, &DESK_ASK_RENEW_KEYS);
    if (args_failing(run->reader)) return false;
    if (args_string(run->reader, &DESK_ASK_RENEW_JOB, &job_hex) != ARGS_GIVEN) return false;
    if (args_u64(run->reader, &DESK_ASK_RENEW_LEASE, lease_seq) != ARGS_GIVEN) return false;
    return desk_ask_parse_hex(job_hex, job_id, ASSIST_ID_BYTES, false);
}

typedef struct desk_ask_renew_prep {
    int64_t lease_end_utc;
    core_str_t body;
} desk_ask_renew_prep;

static bool desk_ask_prepare_renew(const desk_ask_run *run, const desk_job_summary *job,
                                   const desk_ask_lease *lease, desk_ask_renew_prep *prep) {
    uint32_t mins = desk_ask_effective_lease_minutes(run->facts.state);
    desk_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_REFUSED, .reason = DESK_ASK_REASON_FULL};
    if (!desk_ask_calc_lease_end(run->now_utc, mins, &prep->lease_end_utc)) {
        desk_ask_refuse(run, job->job_id, "unavailable", &audit);
        return false;
    }
    if (prep->lease_end_utc < lease->lease_end_utc) prep->lease_end_utc = lease->lease_end_utc;
    if (!desk_ask_build_renew_json(run->scratch->json, sizeof run->scratch->json, prep->lease_end_utc, &prep->body)) {
        audit.reason = DESK_ASK_REASON_UNAVAILABLE;
        desk_ask_refuse(run, job->job_id, "unavailable", &audit);
        return false;
    }
    return true;
}

static void desk_ask_emit_renew(const desk_ask_run *run, const desk_job_summary *job,
                                const desk_ask_lease *lease) {
    desk_ask_renew_prep prep = {0};
    assist_lease_renewed renewed;
    desk_ask_audit_spec audit = {.job_id = job->job_id, .outcome = ASSIST_AUDIT_ALLOWED,
                                 .reason = DESK_ASK_REASON_OK};
    if (!desk_ask_prepare_renew(run, job, lease, &prep)) return;
    memset(&renewed, 0, sizeof renewed);
    memcpy(renewed.job_id, job->job_id, ASSIST_ID_BYTES);
    renewed.lease_seq = lease->lease_seq;
    renewed.lease_end_utc = prep.lease_end_utc;
    renewed.worker_id = lease->worker_id;
    if (!desk_ask_emit_lease_renewed(run->out, &renewed)) return;
    desk_ask_reply_text(run, prep.body, 0, &audit);
    desk_ask_wake_for_lease(run, prep.lease_end_utc);
}

static const desk_ask_lease *desk_ask_active_renew_lease(const desk_ask_run *run, const desk_job_summary *job,
                                                         uint64_t lease_seq) {
    uint32_t slot = desk_ask_find_lease_by_job(run->facts.state, job->job_id);
    const desk_ask_lease *lease;
    desk_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_REFUSED, .reason = DESK_ASK_REASON_LEASE_LOST};
    if (slot == DESK_ASK_NO_SLOT || job->state != DESK_JOB_CLAIMED) {
        desk_ask_refuse(run, job->job_id, "lease_lost", &audit);
        return NULL;
    }
    lease = &run->facts.state->leases[slot];
    if (lease->worker_id != run->call->ticket.person || lease->lease_seq != lease_seq) {
        desk_ask_refuse(run, job->job_id, "lease_lost", &audit);
        return NULL;
    }
    if (run->now_utc >= lease->lease_end_utc) {
        desk_ask_emit_expired_for(run->out, job, lease, run->now_utc);
        desk_ask_refuse(run, job->job_id, "lease_lost", &audit);
        return NULL;
    }
    return lease;
}

static bool desk_ask_renew_sendable(const desk_ask_run *run, const desk_job_summary *job) {
    desk_ask_job_json spec = {0};
    desk_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_REFUSED, .reason = DESK_ASK_REASON_BAD_CONTENT};
    const char *refusal = desk_ask_send_refusal(run, job);
    if (refusal == NULL) refusal = desk_ask_content_refusal(run, job, &spec);
    if (refusal != NULL) desk_ask_refuse(run, job->job_id, refusal, &audit);
    return refusal == NULL;
}

static void desk_ask_check_renew(const desk_ask_run *run, const uint8_t job_id[ASSIST_ID_BYTES],
                                 uint64_t lease_seq) {
    desk_job_summary job;
    const desk_ask_lease *lease;
    desk_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_REFUSED, .reason = DESK_ASK_REASON_LEASE_LOST};
    if (desk_ask_find_history_by_job(run->facts.state, job_id) != DESK_ASK_NO_SLOT) {
        desk_ask_refuse(run, job_id, "lease_lost", &audit);
        return;
    }
    if (!desk_ask_job_active_for(run, job_id, &job)) {
        audit = (desk_ask_audit_spec){.outcome = ASSIST_AUDIT_NOT_FOUND, .reason = DESK_ASK_REASON_JOB_UNKNOWN};
        desk_ask_refuse(run, job_id, "job_unknown", &audit);
        return;
    }
    lease = desk_ask_active_renew_lease(run, &job, lease_seq);
    if (lease != NULL && desk_ask_renew_sendable(run, &job)) desk_ask_emit_renew(run, &job, lease);
}

void desk_ask_do_renew(const desk_ask_run *run) {
    uint8_t job_id[ASSIST_ID_BYTES];
    uint64_t lease_seq = 0;
    desk_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_INVALID, .reason = DESK_ASK_REASON_BAD_ARGS};
    if (!desk_ask_parse_renew(run, job_id, &lease_seq)) {
        desk_ask_refuse(run, NULL, "invalid_argument", &audit);
        return;
    }
    desk_ask_check_renew(run, job_id, lease_seq);
}
