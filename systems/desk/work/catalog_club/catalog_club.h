#ifndef SYSTEMS_DESK_WORK_CATALOG_CLUB_CATALOG_CLUB_H
#define SYSTEMS_DESK_WORK_CATALOG_CLUB_CATALOG_CLUB_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    WORK_CLUB_SCOPE = 2, WORK_CLOCK_TICK = WORK_CLUB_SCOPE * EV_SCOPE_KINDS + 43, WORK_CLOCK_WAKE = WORK_CLUB_SCOPE * EV_SCOPE_KINDS + 44,
    WORK_IO_BLOB_STORED = WORK_CLUB_SCOPE * EV_SCOPE_KINDS + 45, WORK_OUTCALL_WANT = WORK_CLUB_SCOPE * EV_SCOPE_KINDS + 46,
    WORK_OUTCALL_GO = WORK_CLUB_SCOPE * EV_SCOPE_KINDS + 47, WORK_OUTCALL_RESULT = WORK_CLUB_SCOPE * EV_SCOPE_KINDS + 48,
    WORK_OUTCALL_DONE = WORK_CLUB_SCOPE * EV_SCOPE_KINDS + 49, WORK_OUTCALL_REQUEST = WORK_CLUB_SCOPE * EV_SCOPE_KINDS + 50,
    WORK_OUTCALL_ANSWERED = WORK_CLUB_SCOPE * EV_SCOPE_KINDS + 51, WORK_READBACK_WAIT_SET = WORK_CLUB_SCOPE * EV_SCOPE_KINDS + 52,
    WORK_RUN_STOP_WANTED = WORK_CLUB_SCOPE * EV_SCOPE_KINDS + 53, WORK_CLUB_CONFIG_SET = WORK_CLUB_SCOPE * EV_SCOPE_KINDS + 54,
    WORK_CLUB_JOB_CLAIMED = WORK_CLUB_SCOPE * EV_SCOPE_KINDS + 55, WORK_CLUB_REPORT_QUEUED = WORK_CLUB_SCOPE * EV_SCOPE_KINDS + 56,
    WORK_CLUB_REPORT_DONE = WORK_CLUB_SCOPE * EV_SCOPE_KINDS + 57,
    WORK_CLUB_CLAIM_DONE = WORK_CLUB_SCOPE * EV_SCOPE_KINDS + 58,
    WORK_OUTCALL_REQUEST_HEADERS = WORK_CLUB_SCOPE * EV_SCOPE_KINDS + 75,
    WORK_OUTCALL_ANSWERED_HEADERS = WORK_CLUB_SCOPE * EV_SCOPE_KINDS + 76,
    WORK_OUTCALL_REQUEST_BLOBS = WORK_CLUB_SCOPE * EV_SCOPE_KINDS + 79,
    WORK_OUTCALL_ANSWERED_BLOBS = WORK_CLUB_SCOPE * EV_SCOPE_KINDS + 80
};

enum {
    WORK_CLUB_ID_BYTES = 16, WORK_CLUB_HASH_BYTES = 32, WORK_CLUB_HOST_MAX = 253, WORK_CLUB_PATH_MAX = 64, WORK_CLUB_SECRET_MAX = 64,
    WORK_CLUB_CONFIG_TAIL_MAX = 384, WORK_CLUB_TEXT_MAX = 8192, WORK_CLUB_IMAGES_MAX = 4, WORK_CLUB_IMAGE_REF_BYTES = 40, WORK_CLUB_IMAGE_TAIL_MAX = 160,
    WORK_CLUB_IMAGE_LEN_MAX = 16777216, WORK_CLUB_EVIDENCE_MAX = 8, WORK_CLUB_EVIDENCE_TAIL_MAX = 256, WORK_CLUB_URL_MAX = 512,
    WORK_CLUB_REPORT_TAIL_MAX = 768, WORK_CLUB_RENEW_MAX_S = 7200, WORK_CLUB_BACKOFF_BASE_DEFAULT_S = 5, WORK_CLUB_BACKOFF_BASE_MAX_S = 600,
    WORK_CLUB_BACKOFF_MAX_DEFAULT_S = 300, WORK_CLUB_BACKOFF_MAX_LIMIT_S = 3600, WORK_CLUB_BUDGET_DEFAULT_MS = 10000, WORK_CLUB_BUDGET_MAX_MS = 15000,
    WORK_READBACK_WAIT_DEFAULT_TICKS = 600, WORK_READBACK_WAIT_MIN_TICKS = 1,
    WORK_READBACK_WAIT_MAX_TICKS = 86400
};

enum {
    WORK_READBACK_WAIT_SET_BYTES = 8, WORK_RUN_STOP_WANTED_BYTES = 48, WORK_CLUB_CONFIG_SET_BYTES = 24, WORK_CLUB_JOB_CLAIMED_BYTES = 152,
    WORK_CLUB_REPORT_QUEUED_BYTES = 56, WORK_CLUB_REPORT_DONE_BYTES = 48,
    WORK_CLUB_CLAIM_DONE_BYTES = 16
};

enum {
    WORK_STOP_REQ_LEASE_LOST = 1, WORK_STOP_REQ_JOB_UNKNOWN = 2, WORK_STOP_REQ_NOT_ALLOWED = 3,
    WORK_STOP_REQ_NOT_SENDABLE = 4,
    WORK_STOP_REQ_MAX = 4
};

enum {
    WORK_CLUB_RES_LIVE = 1, WORK_CLUB_RES_FAILED = 2, WORK_CLUB_RES_UNKNOWN = 3, WORK_CLUB_RES_STOPPED = 4,
    WORK_CLUB_RES_MAX = 4
};

enum {
    WORK_CLUB_STOP_NONE = 0, WORK_CLUB_STOP_PLAYBOOK = 1, WORK_CLUB_STOP_LOCKED = 2, WORK_CLUB_STOP_PRECOND = 3, WORK_CLUB_STOP_SIGNIN = 4,
    WORK_CLUB_STOP_BLOCKER = 5, WORK_CLUB_STOP_CONTROL = 6, WORK_CLUB_STOP_SCREEN = 7, WORK_CLUB_STOP_PREVIEW = 8, WORK_CLUB_STOP_GATE = 9,
    WORK_CLUB_STOP_MODEL_BAD_REPLY = 10, WORK_CLUB_STOP_IO = 11,
    WORK_CLUB_STOP_MAX = 11
};

enum {
    WORK_CLUB_REASON_NONE = 0, WORK_CLUB_REASON_WAITS_PERSON = 1, WORK_CLUB_REASON_RESTING = 2, WORK_CLUB_REASON_OUTSIDE_HOURS = 3,
    WORK_CLUB_REASON_TOO_SOON = 4, WORK_CLUB_REASON_OTHER_ACTIVE = 5, WORK_CLUB_REASON_DRY_RUN = 6,
    WORK_CLUB_REASON_MAX = 6
};

enum {
    WORK_CLUB_REP_ACKED = 1, WORK_CLUB_REP_LEASE_LOST = 2, WORK_CLUB_REP_JOB_UNKNOWN = 3, WORK_CLUB_REP_NOT_ALLOWED = 4,
    WORK_CLUB_REP_MAX = 4
};

enum {
    WORK_CLUB_CLAIM_EMPTY = 1, WORK_CLUB_CLAIM_BAD_JOB = 2, WORK_CLUB_CLAIM_REFUSED = 3, WORK_CLUB_CLAIM_FAILED = 4, WORK_CLUB_CLAIM_LEASE_LOST = 5,
    WORK_CLUB_CLAIM_RENEWED = 6,
    WORK_CLUB_CLAIM_STOPPED = 7,
    WORK_CLUB_CLAIM_MAX = 7
};

enum {
    WORK_CLUB_WHY_NONE = 0, WORK_CLUB_WHY_OTHER = 1, WORK_CLUB_WHY_WITHDRAWN = 2, WORK_CLUB_WHY_CANCELLED = 3,
    WORK_CLUB_WHY_MOVED = 4, WORK_CLUB_WHY_EVENT_GONE = 5, WORK_CLUB_WHY_EVENT_OVER = 6, WORK_CLUB_WHY_NOT_PUBLIC = 7,
    WORK_CLUB_WHY_NOT_APPROVED = 8, WORK_CLUB_WHY_CHANGED = 9, WORK_CLUB_WHY_CHANNEL_OFF = 10,
    WORK_CLUB_WHY_CLOSED = 11, WORK_CLUB_WHY_NOT_KNOWN = 12,
    WORK_CLUB_WHY_MAX = 12
};

typedef struct work_readback_wait_set {
    uint32_t wait_ticks; uint8_t reserved[4];
} work_readback_wait_set;

typedef struct work_run_stop_wanted {
    uint8_t job_id[WORK_CLUB_ID_BYTES]; uint8_t pub_id[WORK_CLUB_ID_BYTES]; uint64_t lease_seq; uint32_t run_id; uint8_t reason; uint8_t reserved[3];
} work_run_stop_wanted;

typedef struct work_club_config_set {
    uint32_t lease_renew_s; uint32_t report_backoff_base_s; uint32_t report_backoff_max_s; uint16_t host_bytes; uint16_t path_bytes;
    uint16_t secret_name_bytes; uint16_t budget_ms; uint8_t reserved[4];
} work_club_config_set;

typedef struct work_club_image_ref {
    uint8_t blob_hash[WORK_CLUB_HASH_BYTES]; uint32_t byte_len; uint8_t reserved[4];
} work_club_image_ref;

typedef struct work_club_job_claimed {
    uint8_t job_id[WORK_CLUB_ID_BYTES]; uint8_t pub_id[WORK_CLUB_ID_BYTES]; uint8_t playbook_hash[WORK_CLUB_HASH_BYTES];
    uint8_t content_hash[WORK_CLUB_HASH_BYTES]; uint8_t text_hash[WORK_CLUB_HASH_BYTES]; uint64_t lease_seq; int64_t lease_end_utc; uint32_t text_bytes;
    uint16_t site_id; uint8_t flags; uint8_t image_count;
} work_club_job_claimed;

typedef struct work_club_report_queued {
    uint8_t job_id[WORK_CLUB_ID_BYTES]; uint8_t pub_id[WORK_CLUB_ID_BYTES]; uint64_t lease_seq; uint32_t run_id; uint16_t evidence_bytes; uint16_t url_bytes;
    uint8_t result; uint8_t stop_reason; uint8_t submitted; uint8_t evidence_count; uint8_t bad_job; uint8_t reason_detail; uint8_t reserved[2];
} work_club_report_queued;

typedef struct work_club_report_done {
    uint8_t job_id[WORK_CLUB_ID_BYTES]; uint8_t pub_id[WORK_CLUB_ID_BYTES]; uint64_t lease_seq; uint8_t outcome; uint8_t result; uint8_t reserved[6];
} work_club_report_done;

typedef struct work_club_claim_done {
    uint64_t lease_seq; uint32_t http_status; uint8_t outcome; uint8_t detail; uint8_t reserved[2];
} work_club_claim_done;

extern const ev_entry work_readback_wait_set_entry;
extern const ev_entry work_run_stop_wanted_entry;
extern const ev_entry work_club_config_set_entry;
extern const ev_entry work_club_job_claimed_entry;
extern const ev_entry work_club_report_queued_entry;
extern const ev_entry work_club_report_done_entry;
extern const ev_entry work_club_claim_done_entry;

#endif
