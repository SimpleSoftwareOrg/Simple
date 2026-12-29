#ifndef SYSTEMS_POSTING_ASSIST_DESK_JOBS_SRC_DESK_JOBS_INTERNAL_H
#define SYSTEMS_POSTING_ASSIST_DESK_JOBS_SRC_DESK_JOBS_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "systems/posting/assist/desk_jobs/desk_jobs.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum { DESK_SLOT_PUB_DUE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0 };

static const uint32_t DESK_NO_SLOT = 0xFFFFFFFFu;

__attribute__((warn_unused_result)) bool desk_all_zero(const void *bytes, size_t count);
__attribute__((warn_unused_result)) bool desk_playbook_name_valid(const char *name, uint8_t name_bytes);
__attribute__((warn_unused_result)) bool desk_url_valid(const char *url, uint16_t url_bytes);
__attribute__((warn_unused_result)) bool desk_caller_allowed(const desk_jobs_state *state, uint32_t caller_id);
__attribute__((warn_unused_result)) uint8_t desk_wait_reason_of_stop(uint8_t stop_reason);
void desk_clear_outcome(desk_jobs_outcome *outcome);
__attribute__((warn_unused_result)) bool desk_emit_reject(desk_jobs_outcome *outcome, const uint8_t subject[ASSIST_ID_BYTES], uint8_t reason);
__attribute__((warn_unused_result)) bool desk_emit_fixed(desk_jobs_outcome *outcome, uint16_t kind, const void *value, uint32_t bytes);
__attribute__((warn_unused_result)) uint16_t desk_u16_of_size(size_t value);
__attribute__((warn_unused_result)) uint32_t desk_u32_of_size(size_t value);
__attribute__((warn_unused_result)) uint32_t desk_find_open_by_job(const desk_jobs_state *state, const uint8_t job_id[ASSIST_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t desk_find_open_by_pub(const desk_jobs_state *state, const uint8_t pub_id[ASSIST_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t desk_find_evidence_by_pub(const desk_jobs_state *state, const uint8_t pub_id[ASSIST_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t desk_find_oldest_unclaimed(const desk_jobs_state *state);
__attribute__((warn_unused_result)) uint32_t desk_find_free_open_slot(const desk_jobs_state *state);
__attribute__((warn_unused_result)) uint32_t desk_safe_open_count(const desk_jobs_state *state);
__attribute__((warn_unused_result)) uint32_t desk_safe_lease_minutes(const desk_jobs_state *state);
void desk_fill_claim_view(const desk_open_job *job, uint64_t lease_seq, int64_t lease_end_utc,
                          desk_job_claim_view *claim);

void desk_jobs_jobs_on_job_opened(void *state, const ev_head *head, const assist_job_opened *event);
void desk_jobs_jobs_on_job_claimed(void *state, const ev_head *head, const assist_job_claimed *event);
void desk_jobs_jobs_on_lease_expired(void *state, const ev_head *head, const assist_lease_expired *event);
void desk_jobs_jobs_on_job_reported(void *state, const ev_head *head, const assist_job_reported *event, ev_bytes tail);
void desk_jobs_jobs_on_rejected(void *state, const ev_head *head, const assist_rejected *event);
void desk_jobs_jobs_on_playbook_set(void *state, const ev_head *head, const assist_playbook_set *event, ev_bytes tail);
void desk_jobs_jobs_on_pub_due(void *state, const ev_head *head, const editorial_pub_due *event);
void desk_jobs_jobs_on_clock_tick(void *state, const ev_head *head, const clock_tick *event);
void desk_jobs_jobs_on_clock_wake(void *state, const ev_head *head, const clock_wake *event);

__attribute__((warn_unused_result)) const posting_content_state *desk_jobs_read_content(const ev_view *view);
__attribute__((warn_unused_result)) const desk_jobs_state *desk_jobs_read_state(const ev_view *view);
__attribute__((warn_unused_result)) bool desk_jobs_emit_opened(ev_out *out, const assist_job_opened *event);
__attribute__((warn_unused_result)) bool desk_jobs_emit_rejected(ev_out *out, const assist_rejected *event);
void desk_jobs_on_pub_due(const ev_view *view, const ev_head *head, const editorial_pub_due *event, ev_out *out);
void desk_jobs_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);

#endif
