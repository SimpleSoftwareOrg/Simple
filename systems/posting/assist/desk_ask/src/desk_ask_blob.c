#include <string.h>

#include "systems/posting/assist/desk_ask/src/desk_ask_internal.h"

static const char *const DESK_ASK_BLOB_KEYS[3] = {"job_id", "lease_seq", "hash"};

static const args_field DESK_ASK_FIELD_JOB_ID = {.name = "job_id", .missing = "bad", .wrong = "bad", .bad = "bad"};
static const args_field DESK_ASK_FIELD_LEASE_SEQ = {.name = "lease_seq", .missing = "bad", .wrong = "bad",
                                                    .bad = "bad", .low = 1, .high = INT64_MAX};
static const args_field DESK_ASK_FIELD_HASH = {.name = "hash", .missing = "bad", .wrong = "bad", .bad = "bad"};

typedef struct desk_ask_blob_req {
    uint8_t job_id[ASSIST_ID_BYTES];
    uint8_t hash[ASSIST_HASH_BYTES];
    uint64_t lease_seq;
} desk_ask_blob_req;

static bool desk_ask_parse_blob(args_reader *reader, desk_ask_blob_req *req) {
    args_keys keys = {.names = DESK_ASK_BLOB_KEYS, .count = 3u};
    core_str_t job_text = {0};
    core_str_t hash_text = {0};
    (void)args_known(reader, &keys);
    if (args_string(reader, &DESK_ASK_FIELD_JOB_ID, &job_text) != ARGS_GIVEN) return false;
    if (args_u64(reader, &DESK_ASK_FIELD_LEASE_SEQ, &req->lease_seq) != ARGS_GIVEN) return false;
    if (args_string(reader, &DESK_ASK_FIELD_HASH, &hash_text) != ARGS_GIVEN) return false;
    if (args_failing(reader)) return false;
    if (!desk_ask_parse_hex(job_text, req->job_id, ASSIST_ID_BYTES, false)) return false;
    return desk_ask_parse_hex(hash_text, req->hash, ASSIST_HASH_BYTES, false);
}

static void desk_ask_blob_not_found(const desk_ask_run *run, const uint8_t job_id[ASSIST_ID_BYTES]) {
    desk_ask_audit_spec audit = {.job_id = job_id, .outcome = ASSIST_AUDIT_NOT_FOUND,
                                 .reason = DESK_ASK_REASON_JOB_UNKNOWN};
    desk_ask_refuse(run, job_id, "not_found", &audit);
}

static bool desk_ask_blob_lease_live(const desk_ask_run *run, const desk_ask_blob_req *req, desk_job_summary *job) {
    uint32_t slot = desk_ask_find_lease_by_job(run->facts.state, req->job_id);
    const desk_ask_lease *lease = slot == DESK_ASK_NO_SLOT ? NULL : &run->facts.state->leases[slot];
    if (lease == NULL || lease->worker_id != run->call->ticket.person || lease->lease_seq != req->lease_seq ||
        !desk_ask_job_active_for(run, req->job_id, job)) {
        desk_ask_blob_not_found(run, req->job_id);
        return false;
    }
    if (run->now_utc >= lease->lease_end_utc) {
        desk_ask_audit_spec audit = {.job_id = req->job_id, .outcome = ASSIST_AUDIT_REFUSED,
                                     .reason = DESK_ASK_REASON_LEASE_LOST};
        desk_ask_emit_expired_for(run->out, job, lease, run->now_utc);
        desk_ask_refuse(run, req->job_id, "lease_lost", &audit);
        return false;
    }
    return true;
}

void desk_ask_do_blob(const desk_ask_run *run) {
    desk_ask_blob_req req = {0};
    desk_job_summary job;
    desk_ask_job_json spec = {0};
    desk_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_INVALID, .reason = DESK_ASK_REASON_BAD_ARGS};
    if (!desk_ask_parse_blob(run->reader, &req)) {
        desk_ask_refuse(run, NULL, "invalid_argument", &audit);
        return;
    }
    if (!desk_ask_blob_lease_live(run, &req, &job)) return;
    if (desk_ask_content_refusal(run, &job, &spec) != NULL ||
        memcmp(spec.text_hash, req.hash, ASSIST_HASH_BYTES) != 0) {
        desk_ask_blob_not_found(run, req.job_id);
        return;
    }
    audit = (desk_ask_audit_spec){.job_id = req.job_id, .outcome = ASSIST_AUDIT_ALLOWED, .reason = DESK_ASK_REASON_OK};
    desk_ask_reply_text(run, run->scratch->content.text.ptr != NULL ? run->scratch->content.text : (core_str_t){"", 0u},
                        0u, &audit);
}
