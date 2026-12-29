#ifndef SYSTEMS_POSTING_ASSIST_DESK_JOBS_DESK_JOBS_H
#define SYSTEMS_POSTING_ASSIST_DESK_JOBS_DESK_JOBS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

enum {
    DESK_JOBS_OPEN_CAP = 64,
    DESK_JOBS_PENDING_CAP = 64,
    DESK_EVIDENCE_CAP = 4096,
    DESK_LEASE_MINUTES_DEFAULT = 15,
    DESK_LEASE_MINUTES_MIN = 1,
    DESK_LEASE_MINUTES_MAX = 120,
    DESK_SECONDS_PER_MINUTE = 60,
    DESK_EMIT_MAX = 2,
    DESK_EMIT_PAYLOAD_MAX = ASSIST_JOB_REPORTED_BYTES + ASSIST_REPORT_TAIL_MAX,
    DESK_PUB_KEY_INPUT_BYTES = ASSIST_ID_BYTES + 4 + 1,
    DESK_JOB_KEY_INPUT_BYTES = 8 + ASSIST_ID_BYTES,
    DESK_PLAYBOOK_SLOT_BYTES = 72,
    DESK_OPEN_JOB_BYTES = 192,
    DESK_EVIDENCE_RECORD_BYTES = 304,
    DESK_JOBS_STATE_BYTES = 1261808
};

enum {
    DESK_JOB_EMPTY = 0,
    DESK_JOB_UNCLAIMED = 1,
    DESK_JOB_CLAIMED = 2,
    DESK_JOB_REPORTED = 3,
    DESK_JOB_EXPIRED = 4
};

enum {
    DESK_OUTCOME_NONE = 0,
    DESK_OUTCOME_ACCEPTED = 1,
    DESK_OUTCOME_REJECTED = 2,
    DESK_OUTCOME_IGNORED = 3
};

typedef struct desk_playbook_slot {
    uint8_t playbook_hash[ASSIST_HASH_BYTES];
    char playbook_name[ASSIST_PLAYBOOK_NAME_MAX];
    uint8_t name_bytes;
    uint8_t present;
    uint8_t reserved[6];
} desk_playbook_slot;

typedef struct desk_open_job {
    uint8_t job_id[ASSIST_ID_BYTES];
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    int64_t due_utc;
    uint64_t opened_seq;
    uint64_t lease_seq;
    int64_t lease_end_utc;
    uint32_t revision;
    uint32_t worker_id;
    uint16_t attempt;
    uint8_t state;
    uint8_t channel;
    uint8_t playbook_name_bytes;
    uint8_t reserved[3];
    uint8_t approval_hash[ASSIST_HASH_BYTES];
    uint8_t playbook_hash[ASSIST_HASH_BYTES];
    char playbook_name[ASSIST_PLAYBOOK_NAME_MAX];
} desk_open_job;

typedef struct desk_evidence_record {
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t job_id[ASSIST_ID_BYTES];
    uint64_t lease_seq;
    uint8_t hashes[ASSIST_EVIDENCE_MAX][ASSIST_HASH_BYTES];
    uint8_t count;
    uint8_t result;
    uint8_t stop_reason;
    uint8_t channel;
    uint8_t state;
    uint8_t reserved[3];
} desk_evidence_record;

typedef struct desk_jobs_state {
    desk_playbook_slot playbooks[ASSIST_CHANNELS_MAX];
    desk_open_job open_jobs[DESK_JOBS_OPEN_CAP];
    desk_evidence_record evidence[DESK_EVIDENCE_CAP];
    uint64_t next_lease_seq;
    uint64_t open_order;
    uint32_t desk_identity;
    uint32_t lease_minutes;
    uint32_t open_count;
    uint32_t evidence_count;
    uint32_t evidence_head;
    uint32_t unapplied;
    editorial_pub_due pending_due[DESK_JOBS_PENDING_CAP];
    uint8_t pending_used[DESK_JOBS_PENDING_CAP];
    uint32_t pending_count;
    uint32_t wake_s;
} desk_jobs_state;

typedef struct desk_emitted {
    uint16_t kind;
    uint16_t reserved;
    uint32_t len;
    unsigned char payload[DESK_EMIT_PAYLOAD_MAX];
} desk_emitted;

typedef struct desk_jobs_outcome {
    uint8_t status;
    uint8_t reason;
    uint8_t emit_count;
    uint8_t reserved[5];
    desk_emitted emits[DESK_EMIT_MAX];
} desk_jobs_outcome;

typedef struct desk_playbook_req {
    const char *playbook_name;
    uint8_t channel;
    uint8_t name_bytes;
    uint8_t reserved[6];
    uint8_t playbook_hash[ASSIST_HASH_BYTES];
} desk_playbook_req;

typedef struct desk_open_req {
    editorial_pub_due due;
    uint8_t approval_hash[ASSIST_HASH_BYTES];
} desk_open_req;

typedef struct desk_claim_req {
    uint32_t caller_id;
    uint32_t reserved;
    uint8_t job_id[ASSIST_ID_BYTES];
    int64_t now_utc;
} desk_claim_req;

typedef struct desk_report_req {
    uint32_t caller_id;
    uint16_t url_bytes;
    uint8_t result;
    uint8_t stop_reason;
    uint8_t job_id[ASSIST_ID_BYTES];
    uint64_t lease_seq;
    int64_t now_utc;
    uint8_t submitted;
    uint8_t evidence_count;
    uint8_t reserved[6];
    uint8_t evidence_hashes[ASSIST_EVIDENCE_MAX][ASSIST_HASH_BYTES];
    const char *url;
} desk_report_req;

typedef struct desk_job_summary {
    uint8_t job_id[ASSIST_ID_BYTES];
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    int64_t due_utc;
    uint64_t opened_seq;
    uint32_t revision;
    uint8_t state;
    uint8_t channel;
    uint8_t playbook_name_bytes;
    uint8_t reserved;
    uint8_t approval_hash[ASSIST_HASH_BYTES];
    uint8_t playbook_hash[ASSIST_HASH_BYTES];
    char playbook_name[ASSIST_PLAYBOOK_NAME_MAX];
} desk_job_summary;

typedef struct desk_job_claim_view {
    uint8_t job_id[ASSIST_ID_BYTES];
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    uint64_t lease_seq;
    int64_t lease_end_utc;
    uint32_t revision;
    uint8_t channel;
    uint8_t playbook_name_bytes;
    uint8_t reserved[2];
    uint8_t approval_hash[ASSIST_HASH_BYTES];
    uint8_t playbook_hash[ASSIST_HASH_BYTES];
    char playbook_name[ASSIST_PLAYBOOK_NAME_MAX];
    const char *text_selector;
} desk_job_claim_view;

typedef struct desk_evidence_view {
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t job_id[ASSIST_ID_BYTES];
    uint64_t lease_seq;
    uint8_t hashes[ASSIST_EVIDENCE_MAX][ASSIST_HASH_BYTES];
    uint8_t count;
    uint8_t result;
    uint8_t stop_reason;
    uint8_t channel;
    uint8_t state;
    uint8_t reserved[3];
} desk_evidence_view;

typedef struct desk_playbook_view {
    uint8_t playbook_hash[ASSIST_HASH_BYTES];
    char playbook_name[ASSIST_PLAYBOOK_NAME_MAX];
    uint8_t channel;
    uint8_t name_bytes;
    uint8_t reserved[6];
} desk_playbook_view;

typedef struct desk_summary_page {
    desk_job_summary *items;
    size_t cap;
    size_t total;
} desk_summary_page;

typedef struct desk_tick_out {
    desk_jobs_outcome *items;
    size_t cap;
    size_t count;
} desk_tick_out;

_Static_assert(sizeof(desk_playbook_slot) == DESK_PLAYBOOK_SLOT_BYTES, "desk_playbook_slot is 72 bytes");
_Static_assert(sizeof(desk_open_job) == DESK_OPEN_JOB_BYTES, "desk_open_job is 192 bytes");
_Static_assert(sizeof(desk_evidence_record) == DESK_EVIDENCE_RECORD_BYTES, "desk_evidence_record is 304 bytes");
_Static_assert(sizeof(desk_jobs_state) == DESK_JOBS_STATE_BYTES, "desk_jobs_state is 1,261,808 bytes");
_Static_assert(DESK_JOBS_STATE_BYTES <= EV_MAX_STATE_BYTES, "desk_jobs_state fits EV_MAX_STATE_BYTES");
_Static_assert(DESK_JOBS_OPEN_CAP == ASSIST_OPEN_JOBS_MAX, "open job cap matches catalog");
_Static_assert(DESK_EVIDENCE_CAP == 4096, "evidence cap matches publications cap");

extern const ev_module desk_jobs_module;

void desk_jobs_init(desk_jobs_state *state);
__attribute__((warn_unused_result)) bool desk_jobs_set_identity(desk_jobs_state *state, uint32_t desk_identity);
__attribute__((warn_unused_result)) bool desk_jobs_set_lease_minutes(desk_jobs_state *state, uint32_t minutes);

__attribute__((warn_unused_result)) bool desk_jobs_pub_key(const uint8_t post_id[ASSIST_ID_BYTES], uint32_t revision, uint8_t channel,
                                                           uint8_t out_key[ASSIST_ID_BYTES]);
__attribute__((warn_unused_result)) bool desk_jobs_job_key(const uint8_t pub_id[ASSIST_ID_BYTES], uint8_t out_key[ASSIST_ID_BYTES]);
__attribute__((warn_unused_result)) const char *desk_jobs_reason_text(uint8_t reason);
__attribute__((warn_unused_result)) const char *desk_jobs_stop_reason_text(uint8_t stop_reason);
__attribute__((warn_unused_result)) const char *desk_jobs_text_selector(void);

__attribute__((warn_unused_result)) bool desk_jobs_set_playbook(const desk_jobs_state *state, const desk_playbook_req *request,
                                                                desk_jobs_outcome *outcome);
__attribute__((warn_unused_result)) bool desk_jobs_open(const desk_jobs_state *state, const desk_open_req *request, desk_jobs_outcome *outcome);
__attribute__((warn_unused_result)) bool desk_jobs_claim(const desk_jobs_state *state, const desk_claim_req *request, desk_job_claim_view *claim,
                                                         desk_jobs_outcome *outcome);
__attribute__((warn_unused_result)) size_t desk_jobs_tick(const desk_jobs_state *state, int64_t now_utc, desk_tick_out *out);
__attribute__((warn_unused_result)) bool desk_jobs_report(const desk_jobs_state *state, const desk_report_req *request, desk_jobs_outcome *outcome);

__attribute__((warn_unused_result)) bool desk_jobs_fold(desk_jobs_state *state, const ev_head *head, const void *payload);

__attribute__((warn_unused_result)) uint32_t desk_jobs_open_count(const desk_jobs_state *state);
__attribute__((warn_unused_result)) size_t desk_jobs_open_list(const desk_jobs_state *state, desk_summary_page *page);
__attribute__((warn_unused_result)) uint8_t desk_jobs_due(const desk_jobs_state *state, uint32_t caller_id, desk_summary_page *page);
__attribute__((warn_unused_result)) bool desk_jobs_claim_of(const desk_jobs_state *state, const uint8_t job_id[ASSIST_ID_BYTES],
                                                            desk_job_claim_view *claim);
__attribute__((warn_unused_result)) size_t desk_jobs_for_channel(const desk_jobs_state *state, uint8_t channel, desk_summary_page *page);
__attribute__((warn_unused_result)) bool desk_jobs_evidence_of(const desk_jobs_state *state, const uint8_t pub_id[ASSIST_ID_BYTES],
                                                               desk_evidence_view *evidence);
__attribute__((warn_unused_result)) bool desk_jobs_playbook_of(const desk_jobs_state *state, uint8_t channel, desk_playbook_view *playbook);

#endif
