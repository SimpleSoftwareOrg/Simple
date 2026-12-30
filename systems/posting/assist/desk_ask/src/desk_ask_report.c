#include <string.h>

#include "systems/posting/assist/desk_ask/src/desk_ask_internal.h"

static const char *const DESK_ASK_REPORT_NAMES[] = {
    "job_id", "pub_id", "lease_seq", "result", "reason", "stop_reason", "submitted", "url", "evidence_hashes"};
static const args_keys DESK_ASK_REPORT_KEYS = {.names = DESK_ASK_REPORT_NAMES, .count = 9, .echo = ARGS_ECHO_NONE};
static const args_field DESK_ASK_JOB_FIELD = {.name = "job_id", .missing = "bad", .wrong = "bad"};
static const args_field DESK_ASK_PUB_FIELD = {.name = "pub_id", .missing = "bad", .wrong = "bad"};
static const args_field DESK_ASK_LEASE_FIELD = {.name = "lease_seq", .missing = "bad", .wrong = "bad",
                                                .low = 1, .high = INT64_MAX};
static const args_field DESK_ASK_RESULT_FIELD = {.name = "result", .missing = "bad", .wrong = "bad"};
static const args_field DESK_ASK_REASON_FIELD = {.name = "reason", .missing = NULL, .wrong = "bad"};
static const args_field DESK_ASK_STOP_FIELD = {.name = "stop_reason", .missing = "bad", .wrong = "bad",
                                               .low = 0, .high = ASSIST_STOP_IO};
static const args_field DESK_ASK_SUBMITTED_FIELD = {.name = "submitted", .missing = "bad", .wrong = "bad"};
static const args_field DESK_ASK_URL_FIELD = {.name = "url", .missing = NULL, .wrong = "bad"};

static uint8_t desk_ask_parse_result(core_str_t text) {
    if (core_str_eq(text, core_str_from_cstr("live"))) return ASSIST_RESULT_LIVE;
    if (core_str_eq(text, core_str_from_cstr("failed"))) return ASSIST_RESULT_FAILED;
    if (core_str_eq(text, core_str_from_cstr("unknown"))) return ASSIST_RESULT_UNKNOWN;
    if (core_str_eq(text, core_str_from_cstr("stopped"))) return ASSIST_RESULT_STOPPED;
    return 0;
}

static bool desk_ask_parse_evidence(const desk_ask_run *run, desk_ask_report_parsed *parsed) {
    const json_value_t *array = args_value(run->reader, "evidence_hashes");
    size_t count;
    if (array == NULL || json_type(array) != JSON_ARRAY) return false;
    count = json_len(array);
    if (count > DESK_ASK_EVIDENCE_MAX || !desk_ask_narrow_u8(count, &parsed->evidence_count)) return false;
    for (size_t idx = 0; idx < count; idx++) {
        core_str_t item = {NULL, 0};
        if (!json_get_str(json_at(array, idx), &item)) return false;
        if (!desk_ask_parse_hex(item, run->scratch->hashes[idx].bytes, ASSIST_HASH_BYTES, true)) return false;
    }
    return true;
}

static bool desk_ask_parse_report_ids(const desk_ask_run *run, desk_ask_report_parsed *parsed) {
    core_str_t job_hex = {NULL, 0};
    core_str_t pub_hex = {NULL, 0};
    uint64_t lease_seq = 0;
    args_known(run->reader, &DESK_ASK_REPORT_KEYS);
    if (args_failing(run->reader)) return false;
    if (args_string(run->reader, &DESK_ASK_JOB_FIELD, &job_hex) != ARGS_GIVEN) return false;
    if (args_string(run->reader, &DESK_ASK_PUB_FIELD, &pub_hex) != ARGS_GIVEN) return false;
    if (args_u64(run->reader, &DESK_ASK_LEASE_FIELD, &lease_seq) != ARGS_GIVEN) return false;
    if (!desk_ask_parse_hex(job_hex, parsed->job_id, ASSIST_ID_BYTES, false)) return false;
    if (!desk_ask_parse_hex(pub_hex, parsed->pub_id, ASSIST_ID_BYTES, true)) return false;
    parsed->lease_seq = lease_seq;
    return true;
}

static bool desk_ask_parse_report_url(const desk_ask_run *run, desk_ask_report_parsed *parsed) {
    core_str_t url = {NULL, 0};
    args_rc status = args_string(run->reader, &DESK_ASK_URL_FIELD, &url);
    if (status == ARGS_FAILED) return false;
    if (status == ARGS_ABSENT) return true;
    if (parsed->result != ASSIST_RESULT_LIVE || url.len > DESK_ASK_URL_MAX) return false;
    if (!desk_ask_narrow_u16(url.len, &parsed->url_bytes)) return false;
    if (url.len > 0) memcpy(run->scratch->url, url.ptr, url.len);
    return desk_ask_url_valid(run->scratch->url, parsed->url_bytes);
}

static bool desk_ask_parse_report_stop(const desk_ask_run *run, desk_ask_report_parsed *parsed) {
    uint64_t stop_raw = 0;
    bool submitted = false;
    if (args_u64(run->reader, &DESK_ASK_STOP_FIELD, &stop_raw) != ARGS_GIVEN) return false;
    if (!desk_ask_narrow_u8(stop_raw, &parsed->stop_reason)) return false;
    if (args_bool(run->reader, &DESK_ASK_SUBMITTED_FIELD, &submitted) != ARGS_GIVEN) return false;
    parsed->submitted = submitted ? 1u : 0u;
    if (parsed->result == ASSIST_RESULT_STOPPED) return parsed->stop_reason >= ASSIST_STOP_PLAYBOOK;
    return parsed->stop_reason == ASSIST_STOP_NONE;
}

static bool desk_ask_parse_report_body(const desk_ask_run *run, desk_ask_report_parsed *parsed) {
    core_str_t result_text = {NULL, 0};
    core_str_t reason_text = {NULL, 0};
    if (args_string(run->reader, &DESK_ASK_RESULT_FIELD, &result_text) != ARGS_GIVEN) return false;
    parsed->result = desk_ask_parse_result(result_text);
    if (parsed->result == 0) return false;
    if (args_string(run->reader, &DESK_ASK_REASON_FIELD, &reason_text) == ARGS_FAILED) return false;
    if (reason_text.len > DESK_ASK_REASON_TEXT_MAX) return false;
    if (!desk_ask_parse_report_stop(run, parsed)) return false;
    return desk_ask_parse_report_url(run, parsed) && desk_ask_parse_evidence(run, parsed);
}

static void desk_ask_reply_ok(const desk_ask_run *run, const uint8_t job_id[ASSIST_ID_BYTES], uint8_t reason) {
    core_str_t body = {NULL, 0};
    desk_ask_audit_spec audit = {.job_id = job_id, .outcome = ASSIST_AUDIT_ALLOWED, .reason = reason};
    if (!desk_ask_build_ok_json(run->scratch->json, sizeof run->scratch->json, &body)) {
        audit = (desk_ask_audit_spec){.job_id = job_id, .outcome = ASSIST_AUDIT_REFUSED,
                                      .reason = DESK_ASK_REASON_UNAVAILABLE};
        desk_ask_refuse(run, job_id, "unavailable", &audit);
        return;
    }
    desk_ask_reply_text(run, body, 0, &audit);
}

static void desk_ask_fill_reported(const desk_ask_run *run, const desk_job_summary *job,
                                   const desk_ask_report_parsed *parsed, assist_job_reported *report) {
    uint16_t ev_u16 = 0;
    (void)desk_ask_narrow_u16((size_t)parsed->evidence_count * ASSIST_HASH_BYTES, &ev_u16);
    memset(report, 0, sizeof *report);
    memcpy(report->job_id, job->job_id, ASSIST_ID_BYTES);
    memcpy(report->pub_id, job->pub_id, ASSIST_ID_BYTES);
    report->lease_seq = parsed->lease_seq;
    report->worker_id = run->call->ticket.person;
    report->evidence_bytes = ev_u16;
    report->url_bytes = parsed->url_bytes;
    report->channel = job->channel;
    report->result = parsed->result;
    report->stop_reason = parsed->stop_reason;
    report->submitted = parsed->submitted;
    report->evidence_count = parsed->evidence_count;
}

static uint8_t desk_ask_report_reason(const desk_ask_run *run, const desk_job_summary *job) {
    desk_ask_job_json spec = {0};
    return desk_ask_content_refusal(run, job, &spec) == NULL ? DESK_ASK_REASON_OK : DESK_ASK_REASON_BAD_CONTENT;
}

static void desk_ask_emit_reported(const desk_ask_run *run, const desk_job_summary *job,
                                   const desk_ask_report_parsed *parsed) {
    assist_job_reported report;
    uint32_t ev_bytes = (uint32_t)parsed->evidence_count * ASSIST_HASH_BYTES;
    unsigned char *tail;
    desk_ask_fill_reported(run, job, parsed, &report);
    tail = desk_ask_emit_job_reported(run->out, &report, ev_bytes + parsed->url_bytes);
    if (tail == NULL) return;
    for (uint8_t idx = 0; idx < parsed->evidence_count; idx++) {
        memcpy(tail + (size_t)idx * ASSIST_HASH_BYTES, run->scratch->hashes[idx].bytes, ASSIST_HASH_BYTES);
    }
    if (parsed->url_bytes > 0) memcpy(tail + ev_bytes, run->scratch->url, parsed->url_bytes);
    ev_commit(run->out);
    desk_ask_reply_ok(run, job->job_id, desk_ask_report_reason(run, job));
}

static bool desk_ask_handle_history_report(const desk_ask_run *run, const desk_ask_report_parsed *parsed) {
    uint32_t slot = desk_ask_find_history_by_job(run->facts.state, parsed->job_id);
    const desk_ask_history *hist;
    desk_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_REFUSED, .reason = DESK_ASK_REASON_LEASE_LOST};
    if (slot == DESK_ASK_NO_SLOT) return false;
    hist = &run->facts.state->history[slot];
    if (hist->state == DESK_ASK_HIST_REPORTED && hist->lease_seq == parsed->lease_seq &&
        hist->worker_id == run->call->ticket.person) {
        desk_ask_reply_ok(run, parsed->job_id, DESK_ASK_REASON_REPEAT_OK);
        return true;
    }
    desk_ask_refuse(run, parsed->job_id, "lease_lost", &audit);
    return true;
}

static const desk_ask_lease *desk_ask_active_report_lease(const desk_ask_run *run,
                                                          const desk_ask_report_parsed *parsed,
                                                          const desk_job_summary *job) {
    uint32_t slot = desk_ask_find_lease_by_job(run->facts.state, parsed->job_id);
    const desk_ask_lease *lease;
    desk_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_REFUSED, .reason = DESK_ASK_REASON_LEASE_LOST};
    if (slot == DESK_ASK_NO_SLOT || job->state != DESK_JOB_CLAIMED) {
        desk_ask_refuse(run, parsed->job_id, "lease_lost", &audit);
        return NULL;
    }
    lease = &run->facts.state->leases[slot];
    if (lease->worker_id != run->call->ticket.person || lease->lease_seq != parsed->lease_seq) {
        desk_ask_refuse(run, parsed->job_id, "lease_lost", &audit);
        return NULL;
    }
    if (run->now_utc >= lease->lease_end_utc) {
        desk_ask_emit_expired_for(run->out, job, lease, run->now_utc);
        desk_ask_refuse(run, parsed->job_id, "lease_lost", &audit);
        return NULL;
    }
    return lease;
}

static void desk_ask_check_and_report(const desk_ask_run *run, const desk_ask_report_parsed *parsed) {
    desk_job_summary job;
    desk_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_NOT_FOUND, .reason = DESK_ASK_REASON_JOB_UNKNOWN};
    if (!desk_ask_job_active_for(run, parsed->job_id, &job)) {
        desk_ask_refuse(run, parsed->job_id, "job_unknown", &audit);
        return;
    }
    if (desk_ask_active_report_lease(run, parsed, &job) == NULL) return;
    if (!desk_ask_all_zero(parsed->pub_id, ASSIST_ID_BYTES) &&
        memcmp(parsed->pub_id, job.pub_id, ASSIST_ID_BYTES) != 0) {
        audit = (desk_ask_audit_spec){.outcome = ASSIST_AUDIT_INVALID, .reason = DESK_ASK_REASON_BAD_ARGS};
        desk_ask_refuse(run, parsed->job_id, "invalid_argument", &audit);
        return;
    }
    desk_ask_emit_reported(run, &job, parsed);
}

void desk_ask_do_report(const desk_ask_run *run) {
    desk_ask_report_parsed parsed;
    desk_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_INVALID, .reason = DESK_ASK_REASON_BAD_ARGS};
    memset(&parsed, 0, sizeof parsed);
    if (!desk_ask_parse_report_ids(run, &parsed) || !desk_ask_parse_report_body(run, &parsed)) {
        desk_ask_refuse(run, NULL, "invalid_argument", &audit);
        return;
    }
    if (desk_ask_handle_history_report(run, &parsed)) return;
    desk_ask_check_and_report(run, &parsed);
}
