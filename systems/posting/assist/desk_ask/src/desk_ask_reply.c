#include <string.h>

#include "lib/base/core/hex.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/assist/desk_ask/src/desk_ask_internal.h"

static void desk_ask_fill_text_line(rows *builder, const void *subject) {
    const core_str_t *text = subject;
    rows_begin(builder, 1u);
    rows_text(builder, 1u, *text);
}

static void desk_ask_send_rows(ev_out *out, uint64_t conn, core_str_t text, uint8_t is_error) {
    rows_reply reply = {.fill = desk_ask_fill_text_line, .subject = &text, .is_error = is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, conn, &fixed);
    unsigned char *tail = desk_ask_emit_call_reply(out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0) rows_fill(&reply, tail, bytes);
    ev_commit(out);
}

static void desk_ask_emit_blob_audit(const call_request *call, ev_out *out, const desk_ask_audit_spec *audit) {
    assist_desk_blob_audited entry;
    memset(&entry, 0, sizeof entry);
    if (audit->job_id != NULL) memcpy(entry.job_id, audit->job_id, ASSIST_ID_BYTES);
    entry.call_conn = call->ticket.conn;
    entry.person = call->ticket.person;
    entry.action = ASSIST_DESK_BLOB_ACTION;
    entry.caller = call->ticket.caller;
    entry.outcome = audit->outcome;
    entry.reason = audit->reason;
    desk_ask_emit_desk_blob_audited(out, &entry);
}

static void desk_ask_emit_audit(const desk_ask_run *run, const desk_ask_audit_spec *audit) {
    assist_desk_audited entry;
    if (run->action == ASSIST_DESK_TOOL_BLOB) { desk_ask_emit_blob_audit(run->call, run->out, audit); return; }
    memset(&entry, 0, sizeof entry);
    if (audit->job_id != NULL) memcpy(entry.job_id, audit->job_id, ASSIST_ID_BYTES);
    entry.call_conn = run->call->ticket.conn;
    entry.person = run->call->ticket.person;
    entry.action = run->action;
    entry.caller = run->call->ticket.caller;
    entry.outcome = audit->outcome;
    entry.reason = audit->reason;
    desk_ask_emit_desk_audited(run->out, &entry);
}

void desk_ask_reply_text(const desk_ask_run *run, core_str_t text, uint8_t is_error,
                         const desk_ask_audit_spec *audit) {
    desk_ask_emit_audit(run, audit);
    desk_ask_send_rows(run->out, run->call->ticket.conn, text, is_error);
}

void desk_ask_refuse(const desk_ask_run *run, const uint8_t *job_id, const char *word,
                     const desk_ask_audit_spec *audit) {
    desk_ask_audit_spec filled = *audit;
    if (job_id != NULL) filled.job_id = job_id;
    desk_ask_reply_text(run, core_str_from_cstr(word), 1u, &filled);
}

void desk_ask_reply_broken(const call_request *call, ev_out *out, uint8_t action) {
    desk_ask_audit_spec blob_spec = {.outcome = ASSIST_AUDIT_REFUSED, .reason = DESK_ASK_REASON_UNAVAILABLE};
    assist_desk_audited entry;
    if (action == ASSIST_DESK_TOOL_BLOB) {
        desk_ask_emit_blob_audit(call, out, &blob_spec);
        desk_ask_send_rows(out, call->ticket.conn, core_str_from_cstr("unavailable"), 1u);
        return;
    }
    memset(&entry, 0, sizeof entry);
    entry.call_conn = call->ticket.conn;
    entry.person = call->ticket.person;
    entry.action = action;
    entry.caller = call->ticket.caller;
    entry.outcome = ASSIST_AUDIT_REFUSED;
    entry.reason = DESK_ASK_REASON_UNAVAILABLE;
    desk_ask_emit_desk_audited(out, &entry);
    desk_ask_send_rows(out, call->ticket.conn, core_str_from_cstr("unavailable"), 1u);
}

static void desk_ask_put_kv(json_writer_t *writer, const char *key, core_str_t value) {
    json_w_key(writer, core_str_from_cstr(key));
    json_w_string(writer, value);
}

static void desk_ask_put_hex(json_writer_t *writer, const char *key, const uint8_t *bytes, size_t len) {
    char hex[ASSIST_HASH_BYTES * CORE_HEX_SIGNS_OF_BYTE];
    if (len > ASSIST_HASH_BYTES) return;
    core_hex_write(hex, bytes, len);
    desk_ask_put_kv(writer, key, (core_str_t){hex, len * CORE_HEX_SIGNS_OF_BYTE});
}

bool desk_ask_build_none_json(char *buf, size_t cap, core_str_t *out) {
    core_buf_t target;
    json_writer_t writer;
    if (!core_buf_init(&target, buf, cap) || !json_w_init(&writer, &target)) return false;
    json_w_begin_object(&writer);
    desk_ask_put_kv(&writer, "status", core_str_from_cstr("none"));
    json_w_end_object(&writer);
    if (!json_w_done(&writer)) return false;
    *out = core_buf_str(&target);
    return true;
}

bool desk_ask_build_ok_json(char *buf, size_t cap, core_str_t *out) {
    core_buf_t target;
    json_writer_t writer;
    if (!core_buf_init(&target, buf, cap) || !json_w_init(&writer, &target)) return false;
    json_w_begin_object(&writer);
    desk_ask_put_kv(&writer, "status", core_str_from_cstr("ok"));
    json_w_end_object(&writer);
    if (!json_w_done(&writer)) return false;
    *out = core_buf_str(&target);
    return true;
}

bool desk_ask_build_renew_json(char *buf, size_t cap, int64_t lease_end_utc, core_str_t *out) {
    core_buf_t target;
    json_writer_t writer;
    if (lease_end_utc <= 0 || !core_buf_init(&target, buf, cap) || !json_w_init(&writer, &target)) return false;
    json_w_begin_object(&writer);
    desk_ask_put_kv(&writer, "status", core_str_from_cstr("ok"));
    json_w_key(&writer, core_str_from_cstr("lease_end_utc"));
    json_w_i64(&writer, lease_end_utc);
    json_w_end_object(&writer);
    if (!json_w_done(&writer)) return false;
    *out = core_buf_str(&target);
    return true;
}

static void desk_ask_write_job_ids(json_writer_t *writer, const desk_ask_job_json *spec) {
    desk_ask_put_kv(writer, "status", core_str_from_cstr("job"));
    desk_ask_put_hex(writer, "job_id", spec->job->job_id, ASSIST_ID_BYTES);
    desk_ask_put_hex(writer, "pub_id", spec->job->pub_id, ASSIST_ID_BYTES);
    desk_ask_put_hex(writer, "playbook_hash", spec->job->playbook_hash, ASSIST_HASH_BYTES);
    desk_ask_put_hex(writer, "content_hash", spec->job->approval_hash, ASSIST_HASH_BYTES);
}

static void desk_ask_write_job_fields(json_writer_t *writer, const desk_ask_job_json *spec) {
    json_w_key(writer, core_str_from_cstr("lease_seq"));
    json_w_u64(writer, spec->lease_seq);
    json_w_key(writer, core_str_from_cstr("lease_end_utc"));
    json_w_i64(writer, spec->lease_end_utc);
    json_w_key(writer, core_str_from_cstr("site_id"));
    json_w_u64(writer, spec->site_id);
    json_w_key(writer, core_str_from_cstr("flags"));
    json_w_u64(writer, spec->flags);
    desk_ask_put_hex(writer, "text_hash", spec->text_hash, ASSIST_HASH_BYTES);
    json_w_key(writer, core_str_from_cstr("text_bytes"));
    json_w_u64(writer, spec->text_bytes);
    json_w_key(writer, core_str_from_cstr("images"));
    json_w_begin_array(writer);
    json_w_end_array(writer);
}

bool desk_ask_build_job_json(char *buf, size_t cap, const desk_ask_job_json *spec, core_str_t *out) {
    core_buf_t target;
    json_writer_t writer;
    if (spec == NULL || spec->job == NULL || !core_buf_init(&target, buf, cap) || !json_w_init(&writer, &target)) {
        return false;
    }
    json_w_begin_object(&writer);
    desk_ask_write_job_ids(&writer, spec);
    desk_ask_write_job_fields(&writer, spec);
    json_w_end_object(&writer);
    if (!json_w_done(&writer)) return false;
    *out = core_buf_str(&target);
    return true;
}

void desk_ask_emit_expired_for(ev_out *out, const desk_job_summary *job, const desk_ask_lease *lease,
                               int64_t now_utc) {
    assist_lease_expired expired;
    memset(&expired, 0, sizeof expired);
    memcpy(expired.job_id, job->job_id, ASSIST_ID_BYTES);
    memcpy(expired.pub_id, job->pub_id, ASSIST_ID_BYTES);
    expired.lease_seq = lease->lease_seq;
    expired.expired_utc = now_utc;
    expired.worker_id = lease->worker_id;
    expired.channel = job->channel;
    desk_ask_emit_lease_expired(out, &expired);
}

void desk_ask_wake_for_lease(const desk_ask_run *run, int64_t lease_end_utc) {
    int64_t left = lease_end_utc > run->now_utc ? lease_end_utc - run->now_utc : 1;
    uint32_t secs = CLOCKWAKE_DATA_MAX_S;
    clockwake_need need;
    if (left > CLOCKWAKE_DATA_MAX_S) left = CLOCKWAKE_DATA_MAX_S;
    (void)desk_ask_narrow_u32((size_t)left, &secs);
    need = (clockwake_need){.seconds = secs, .data_time = true};
    clockwake_after_step(run->out, ASSIST_CLOCK_WAKE, need, run->facts.state->wake_s);
}
