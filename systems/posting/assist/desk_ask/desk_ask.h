#ifndef SYSTEMS_POSTING_ASSIST_DESK_ASK_DESK_ASK_H
#define SYSTEMS_POSTING_ASSIST_DESK_ASK_DESK_ASK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/assist/desk_jobs/desk_jobs.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    DESK_ASK_ARENA_BYTES = 32768,
    DESK_ASK_TEXT_BYTES = 4096,
    DESK_ASK_JSON_BYTES = 2048,
    DESK_ASK_CALLERS_CAP = 16,
    DESK_ASK_LEASES_CAP = 64,
    DESK_ASK_HISTORY_CAP = 4096,
    DESK_ASK_AUDIT_CAP = 64,
    DESK_ASK_LEASE_DEFAULT_MIN = 15,
    DESK_ASK_LEASE_MIN = 1,
    DESK_ASK_LEASE_MAX = 120,
    DESK_ASK_SECONDS_PER_MIN = 60,
    DESK_ASK_TEXT_MAX = 8192,
    DESK_ASK_REFUSAL_BYTES = 96,
    DESK_ASK_EVIDENCE_MAX = 8,
    DESK_ASK_URL_MAX = 512,
    DESK_ASK_REASON_TEXT_MAX = 64,
    DESK_ASK_REPORT_BUF_MAX = ASSIST_JOB_REPORTED_BYTES + ASSIST_REPORT_TAIL_MAX,
    DESK_ASK_STATE_BYTES = 135984
};

enum {
    DESK_ASK_CONTENT_OK = 0,
    DESK_ASK_CONTENT_NOT_FOUND = 1,
    DESK_ASK_CONTENT_UNTYPEABLE = 2,
    DESK_ASK_CONTENT_TOO_LONG = 3,
    DESK_ASK_CONTENT_BAD_ARG = 4
};

enum {
    DESK_ASK_HIST_EMPTY = 0,
    DESK_ASK_HIST_REPORTED = 1,
    DESK_ASK_HIST_EXPIRED = 2
};

enum {
    DESK_ASK_REASON_OK = 0,
    DESK_ASK_REASON_NOT_ALLOWED = 1,
    DESK_ASK_REASON_UNKNOWN_TOOL = 2,
    DESK_ASK_REASON_BAD_ARGS = 3,
    DESK_ASK_REASON_JOB_UNKNOWN = 4,
    DESK_ASK_REASON_LEASE_LOST = 5,
    DESK_ASK_REASON_UNAVAILABLE = 6,
    DESK_ASK_REASON_BAD_CONTENT = 7,
    DESK_ASK_REASON_REPEAT_OK = 8,
    DESK_ASK_REASON_FULL = 9
};

typedef struct desk_ask_caller {
    uint32_t person;
    uint8_t enabled;
    uint8_t used;
    uint8_t reserved[2];
} desk_ask_caller;

typedef struct desk_ask_site {
    uint16_t site_id;
    uint8_t flags;
    uint8_t present;
    uint8_t reserved[4];
} desk_ask_site;

typedef struct desk_ask_lease {
    uint8_t job_id[ASSIST_ID_BYTES];
    uint64_t lease_seq;
    int64_t lease_end_utc;
    uint32_t worker_id;
    uint8_t used;
    uint8_t reserved[3];
} desk_ask_lease;

typedef struct desk_ask_history {
    uint8_t job_id[ASSIST_ID_BYTES];
    uint64_t lease_seq;
    uint32_t worker_id;
    uint8_t state;
    uint8_t reserved[3];
} desk_ask_history;

typedef struct desk_ask_hash {
    uint8_t bytes[ASSIST_HASH_BYTES];
} desk_ask_hash;

typedef struct desk_ask_state {
    desk_ask_caller callers[DESK_ASK_CALLERS_CAP];
    desk_ask_site sites[ASSIST_CHANNELS_MAX];
    desk_ask_lease leases[DESK_ASK_LEASES_CAP];
    desk_ask_history history[DESK_ASK_HISTORY_CAP];
    assist_desk_audited audits[DESK_ASK_AUDIT_CAP];
    uint64_t next_lease_seq;
    uint32_t lease_minutes;
    uint32_t caller_count;
    uint32_t lease_count;
    uint32_t history_count;
    uint32_t history_head;
    uint32_t audit_head;
    uint32_t audit_count;
    uint32_t audit_total;
    uint32_t unapplied;
    uint32_t wake_s;
} desk_ask_state;

typedef struct desk_ask_content_result {
    uint32_t status;
    uint32_t bytes;
    uint32_t untypeable_count;
    uint32_t field_count;
} desk_ask_content_result;

typedef struct desk_ask_scratch {
    _Alignas(16) unsigned char arena[DESK_ASK_ARENA_BYTES];
    char text[DESK_ASK_TEXT_BYTES];
    char json[DESK_ASK_JSON_BYTES];
    char reply[DESK_ASK_JSON_BYTES];
    char blob[DESK_ASK_TEXT_MAX];
    char refusal[DESK_ASK_REFUSAL_BYTES];
    desk_ask_hash hashes[DESK_ASK_EVIDENCE_MAX];
    char url[DESK_ASK_URL_MAX];
    unsigned char report_buf[DESK_ASK_REPORT_BUF_MAX];
    posting_content_view content;
    posting_content_approval approval;
    desk_job_summary summaries[DESK_JOBS_OPEN_CAP];
} desk_ask_scratch;

_Static_assert(sizeof(desk_ask_caller) == 8, "desk_ask_caller is 8 bytes");
_Static_assert(sizeof(desk_ask_site) == 8, "desk_ask_site is 8 bytes");
_Static_assert(sizeof(desk_ask_lease) == 40, "desk_ask_lease is 40 bytes");
_Static_assert(sizeof(desk_ask_history) == 32, "desk_ask_history is 32 bytes");
_Static_assert(sizeof(desk_ask_hash) == 32, "desk_ask_hash is 32 bytes");
_Static_assert(sizeof(desk_ask_state) == DESK_ASK_STATE_BYTES, "desk_ask_state is 135984 bytes");
_Static_assert(DESK_ASK_STATE_BYTES <= EV_MAX_STATE_BYTES, "desk_ask_state fits EV_MAX_STATE_BYTES");

extern const ev_module desk_ask_module;

void desk_ask_init(desk_ask_state *state);
__attribute__((warn_unused_result)) bool desk_ask_fold(desk_ask_state *state, const ev_head *head, const void *payload);
__attribute__((warn_unused_result)) bool desk_ask_caller_allowed(const desk_ask_state *state, uint32_t person);
__attribute__((warn_unused_result)) uint32_t desk_ask_caller_count(const desk_ask_state *state);
__attribute__((warn_unused_result)) uint32_t desk_ask_lease_minutes(const desk_ask_state *state);
__attribute__((warn_unused_result)) uint32_t desk_ask_active_lease_count(const desk_ask_state *state);
__attribute__((warn_unused_result)) uint32_t desk_ask_audit_total(const desk_ask_state *state);
__attribute__((warn_unused_result)) const assist_desk_audited *desk_ask_audit_last(const desk_ask_state *state);
__attribute__((warn_unused_result)) uint32_t desk_ask_unapplied_count(const desk_ask_state *state);
__attribute__((warn_unused_result)) desk_ask_content_result desk_ask_build_content_json(const posting_content_state *content,
                                                                                        const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                                                                        char *out, size_t cap);

#endif
