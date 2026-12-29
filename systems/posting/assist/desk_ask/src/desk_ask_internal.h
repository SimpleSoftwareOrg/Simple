#ifndef SYSTEMS_POSTING_ASSIST_DESK_ASK_SRC_DESK_ASK_INTERNAL_H
#define SYSTEMS_POSTING_ASSIST_DESK_ASK_SRC_DESK_ASK_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/posting/assist/desk_ask/desk_ask.h"

static const uint32_t DESK_ASK_NO_SLOT = 0xFFFFFFFFu;

typedef struct desk_ask_facts {
    const desk_ask_state *state;
    const desk_jobs_state *jobs;
    const posting_content_state *content;
} desk_ask_facts;

typedef struct desk_ask_run {
    const call_request *call;
    ev_out *out;
    desk_ask_facts facts;
    desk_ask_scratch *scratch;
    args_reader *reader;
    int64_t now_utc;
    uint8_t action;
    uint8_t reserved[7];
} desk_ask_run;

typedef struct desk_ask_audit_spec {
    const uint8_t *job_id;
    uint8_t outcome;
    uint8_t reason;
    uint8_t reserved[6];
} desk_ask_audit_spec;

typedef struct desk_ask_job_json {
    const desk_job_summary *job;
    uint64_t lease_seq;
    int64_t lease_end_utc;
    uint16_t site_id;
    uint8_t flags;
    uint8_t reserved[5];
    uint8_t text_hash[ASSIST_HASH_BYTES];
    uint32_t text_bytes;
    uint32_t pad_bytes;
} desk_ask_job_json;

typedef struct desk_ask_report_parsed {
    uint8_t job_id[ASSIST_ID_BYTES];
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint64_t lease_seq;
    uint16_t url_bytes;
    uint8_t result;
    uint8_t stop_reason;
    uint8_t submitted;
    uint8_t evidence_count;
    uint8_t reserved[2];
} desk_ask_report_parsed;

__attribute__((warn_unused_result)) bool desk_ask_all_zero(const void *bytes, size_t len);
__attribute__((warn_unused_result)) bool desk_ask_parse_hex(core_str_t text, uint8_t *out, size_t out_bytes, bool allow_zero);
void desk_ask_format_hex(const uint8_t *bytes, size_t len, char *out);
__attribute__((warn_unused_result)) bool desk_ask_narrow_u8(uint64_t value, uint8_t *out);
__attribute__((warn_unused_result)) bool desk_ask_narrow_u16(size_t value, uint16_t *out);
__attribute__((warn_unused_result)) bool desk_ask_narrow_u32(size_t value, uint32_t *out);
__attribute__((warn_unused_result)) bool desk_ask_url_valid(const char *url, uint16_t url_bytes);
__attribute__((warn_unused_result)) int64_t desk_ask_now_utc(const ev_head *head);
__attribute__((warn_unused_result)) uint32_t desk_ask_effective_lease_minutes(const desk_ask_state *state);
__attribute__((warn_unused_result)) uint64_t desk_ask_next_lease_seq(const desk_ask_state *state, const desk_jobs_state *jobs);
__attribute__((warn_unused_result)) bool desk_ask_calc_lease_end(int64_t now_utc, uint32_t minutes, int64_t *out_end);
__attribute__((warn_unused_result)) uint32_t desk_ask_find_lease_by_job(const desk_ask_state *state, const uint8_t job_id[ASSIST_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t desk_ask_find_lease_by_worker(const desk_ask_state *state, uint32_t worker_id);
__attribute__((warn_unused_result)) uint32_t desk_ask_find_history_by_job(const desk_ask_state *state, const uint8_t job_id[ASSIST_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t desk_ask_find_open_job(const desk_jobs_state *jobs, const uint8_t job_id[ASSIST_ID_BYTES]);
__attribute__((warn_unused_result)) bool desk_ask_job_active_for(const desk_ask_run *run, const uint8_t job_id[ASSIST_ID_BYTES], desk_job_summary *out_job);
__attribute__((warn_unused_result)) clockwake_need desk_ask_lease_need(const desk_ask_state *state, int64_t now_utc, const uint8_t *skip_job);

void desk_ask_reply_text(const desk_ask_run *run, core_str_t text, uint8_t is_error, const desk_ask_audit_spec *audit);
void desk_ask_refuse(const desk_ask_run *run, const uint8_t *job_id, const char *word, const desk_ask_audit_spec *audit);
void desk_ask_reply_broken(const call_request *call, ev_out *out, uint8_t action);
__attribute__((warn_unused_result)) bool desk_ask_build_none_json(char *buf, size_t cap, core_str_t *out);
__attribute__((warn_unused_result)) bool desk_ask_build_ok_json(char *buf, size_t cap, core_str_t *out);
__attribute__((warn_unused_result)) bool desk_ask_build_renew_json(char *buf, size_t cap, int64_t lease_end_utc, core_str_t *out);
__attribute__((warn_unused_result)) bool desk_ask_build_job_json(char *buf, size_t cap, const desk_ask_job_json *spec, core_str_t *out);
void desk_ask_emit_expired_for(ev_out *out, const desk_job_summary *job, const desk_ask_lease *lease, int64_t now_utc);
void desk_ask_wake_for_lease(const desk_ask_run *run, int64_t lease_end_utc);

void desk_ask_do_claim(const desk_ask_run *run);
void desk_ask_do_report(const desk_ask_run *run);
void desk_ask_do_renew(const desk_ask_run *run);
void desk_ask_do_blob(const desk_ask_run *run);
void desk_ask_format_untypeable(uint32_t count, char *buf, size_t cap);
__attribute__((warn_unused_result)) const char *desk_ask_send_refusal(const desk_ask_run *run, const desk_job_summary *job);
__attribute__((warn_unused_result)) const char *desk_ask_content_refusal(const desk_ask_run *run, const desk_job_summary *job,
                                                                         desk_ask_job_json *spec);

void desk_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);
void desk_ask_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);

void desk_ask_state_on_desk_caller_set(void *raw_state, const ev_head *head, const assist_desk_caller_set *event);
void desk_ask_state_on_desk_site_set(void *raw_state, const ev_head *head, const assist_desk_site_set *event);
void desk_ask_state_on_desk_lease_minutes_set(void *raw_state, const ev_head *head,
                                              const assist_desk_lease_minutes_set *event);
void desk_ask_state_on_job_claimed(void *raw_state, const ev_head *head, const assist_job_claimed *event);
void desk_ask_state_on_lease_renewed(void *raw_state, const ev_head *head, const assist_lease_renewed *event);
void desk_ask_state_on_lease_expired(void *raw_state, const ev_head *head, const assist_lease_expired *event);
void desk_ask_state_on_job_reported(void *raw_state, const ev_head *head, const assist_job_reported *event,
                                    ev_bytes tail);
void desk_ask_state_on_desk_audited(void *raw_state, const ev_head *head, const assist_desk_audited *event);
void desk_ask_state_on_desk_blob_audited(void *raw_state, const ev_head *head,
                                         const assist_desk_blob_audited *event);
void desk_ask_state_on_clock_tick(void *raw_state, const ev_head *head, const clock_tick *event);
void desk_ask_state_on_clock_wake(void *raw_state, const ev_head *head, const clock_wake *event);

__attribute__((warn_unused_result)) const desk_ask_state *desk_ask_read_state(const ev_view *view);
__attribute__((warn_unused_result)) const desk_jobs_state *desk_ask_read_jobs(const ev_view *view);
__attribute__((warn_unused_result)) const posting_content_state *desk_ask_read_content(const ev_view *view);
__attribute__((warn_unused_result)) bool desk_ask_emit_job_claimed(ev_out *out, const assist_job_claimed *event);
__attribute__((warn_unused_result)) bool desk_ask_emit_lease_renewed(ev_out *out, const assist_lease_renewed *event);
__attribute__((warn_unused_result)) bool desk_ask_emit_lease_expired(ev_out *out, const assist_lease_expired *event);
__attribute__((warn_unused_result)) unsigned char *desk_ask_emit_job_reported(ev_out *out, const assist_job_reported *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool desk_ask_emit_desk_audited(ev_out *out, const assist_desk_audited *event);
__attribute__((warn_unused_result)) bool desk_ask_emit_desk_blob_audited(ev_out *out, const assist_desk_blob_audited *event);
__attribute__((warn_unused_result)) unsigned char *desk_ask_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

#endif
