#ifndef SYSTEMS_POSTING_ASSIST_CATALOG_ASSIST_CATALOG_H
#define SYSTEMS_POSTING_ASSIST_CATALOG_ASSIST_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"

enum {
    ASSIST_SCOPE = 4,
    ASSIST_JOB_OPENED = ASSIST_SCOPE * EV_SCOPE_KINDS + 0,
    ASSIST_JOB_CLAIMED = ASSIST_SCOPE * EV_SCOPE_KINDS + 1,
    ASSIST_LEASE_EXPIRED = ASSIST_SCOPE * EV_SCOPE_KINDS + 2,
    ASSIST_JOB_REPORTED = ASSIST_SCOPE * EV_SCOPE_KINDS + 3,
    ASSIST_REJECTED = ASSIST_SCOPE * EV_SCOPE_KINDS + 4,
    ASSIST_PLAYBOOK_SET = ASSIST_SCOPE * EV_SCOPE_KINDS + 5,
    ASSIST_MANUAL_OPENED = ASSIST_SCOPE * EV_SCOPE_KINDS + 6,
    ASSIST_MANUAL_LINK_RECORDED = ASSIST_SCOPE * EV_SCOPE_KINDS + 7,
    ASSIST_MANUAL_CLOSED = ASSIST_SCOPE * EV_SCOPE_KINDS + 8,
    ASSIST_MANUAL_ALERTED = ASSIST_SCOPE * EV_SCOPE_KINDS + 9,
    ASSIST_CLOCK_TICK = ASSIST_SCOPE * EV_SCOPE_KINDS + 10,
    ASSIST_CLOCK_WAKE = ASSIST_SCOPE * EV_SCOPE_KINDS + 11,
    ASSIST_CALL_ASKED = ASSIST_SCOPE * EV_SCOPE_KINDS + 12,
    ASSIST_CALL_REPLY = ASSIST_SCOPE * EV_SCOPE_KINDS + 13,
    ASSIST_DECLARE_ROW = ASSIST_SCOPE * EV_SCOPE_KINDS + 14,
    ASSIST_DESK_CALLER_SET = ASSIST_SCOPE * EV_SCOPE_KINDS + 15,
    ASSIST_DESK_SITE_SET = ASSIST_SCOPE * EV_SCOPE_KINDS + 16,
    ASSIST_DESK_LEASE_MINUTES_SET = ASSIST_SCOPE * EV_SCOPE_KINDS + 17,
    ASSIST_LEASE_RENEWED = ASSIST_SCOPE * EV_SCOPE_KINDS + 18,
    ASSIST_DESK_AUDITED = ASSIST_SCOPE * EV_SCOPE_KINDS + 19,
    ASSIST_SETUP_AUDITED = ASSIST_SCOPE * EV_SCOPE_KINDS + 20,
    ASSIST_IO_BLOB_PART = ASSIST_SCOPE * EV_SCOPE_KINDS + 21,
    ASSIST_IO_BLOB_CLOSE = ASSIST_SCOPE * EV_SCOPE_KINDS + 22,
    ASSIST_IO_BLOB_STORED = ASSIST_SCOPE * EV_SCOPE_KINDS + 23,
    ASSIST_MANUAL_AUDITED = ASSIST_SCOPE * EV_SCOPE_KINDS + 24,
    ASSIST_DESK_BLOB_AUDITED = ASSIST_SCOPE * EV_SCOPE_KINDS + 25
};

enum {
    ASSIST_ENTRIES = 26,
    ASSIST_LIBRARIES = 4,
    ASSIST_ID_BYTES = 16,
    ASSIST_HASH_BYTES = 32,
    ASSIST_CHANNELS_MAX = 16,
    ASSIST_ATTEMPTS_MAX = 100,
    ASSIST_OPEN_JOBS_MAX = 64,
    ASSIST_MANUAL_OPEN_MAX = 64,
    ASSIST_PLAYBOOK_NAME_MAX = 32,
    ASSIST_EVIDENCE_MAX = 8,
    ASSIST_EVIDENCE_BYTES_MAX = 256,
    ASSIST_URL_MAX = 512,
    ASSIST_REPORT_TAIL_MAX = 768
};

enum {
    ASSIST_JOB_OPENED_BYTES = 160,
    ASSIST_JOB_CLAIMED_BYTES = 40,
    ASSIST_LEASE_EXPIRED_BYTES = 56,
    ASSIST_JOB_REPORTED_BYTES = 56,
    ASSIST_REJECTED_BYTES = 24,
    ASSIST_PLAYBOOK_SET_BYTES = 40,
    ASSIST_MANUAL_OPENED_BYTES = 80,
    ASSIST_MANUAL_LINK_RECORDED_BYTES = 32,
    ASSIST_MANUAL_CLOSED_BYTES = 32,
    ASSIST_MANUAL_ALERTED_BYTES = 32,
    ASSIST_DESK_CALLER_SET_BYTES = 8,
    ASSIST_DESK_SITE_SET_BYTES = 8,
    ASSIST_DESK_LEASE_MINUTES_BYTES = 8,
    ASSIST_LEASE_RENEWED_BYTES = 40,
    ASSIST_DESK_AUDITED_BYTES = 32,
    ASSIST_SETUP_AUDITED_BYTES = 56,
    ASSIST_MANUAL_AUDITED_BYTES = 32,
    ASSIST_DESK_BLOB_AUDITED_BYTES = 32
};

enum {
    ASSIST_DESK_TOOL_BLOB = 12,
    ASSIST_DESK_BLOB_ACTION = 0
};

enum {
    ASSIST_MANUAL_TOOL_FIRST = 8,
    ASSIST_MANUAL_TOOLS = 4,
    ASSIST_MANUAL_TOOL_LAST = 11,
    ASSIST_MANUAL_ACTION_LIST = 0,
    ASSIST_MANUAL_ACTION_PACK = 1,
    ASSIST_MANUAL_ACTION_POSTED = 2,
    ASSIST_MANUAL_ACTION_SKIP = 3,
    ASSIST_MANUAL_ACTION_UNKNOWN = 4
};

enum {
    ASSIST_SETUP_TOOL_FIRST = 3,
    ASSIST_SETUP_TOOLS = 5,
    ASSIST_SETUP_TOOL_LAST = 7,
    ASSIST_SETUP_SETTING_MAX = 15,
    ASSIST_SETUP_OUTCOME_ALLOWED = 1,
    ASSIST_SETUP_OUTCOME_REFUSED = 2,
    ASSIST_SETUP_OUTCOME_NOT_FOUND = 3,
    ASSIST_SETUP_OUTCOME_INVALID = 4,
    ASSIST_SETUP_REASON_MAX = 63
};

enum {
    ASSIST_DESK_TOOL_CLAIM = 0,
    ASSIST_DESK_TOOL_REPORT = 1,
    ASSIST_DESK_TOOL_RENEW = 2,
    ASSIST_DESK_TOOL_UNKNOWN = 3,
    ASSIST_DESK_TOOLS = 3,
    ASSIST_DESK_ACTIONS = 3,
    ASSIST_DESK_FAMILIES = 0,
    ASSIST_DESK_CALLERS_MAX = 16,
    ASSIST_DESK_LEASE_MIN = 1,
    ASSIST_DESK_LEASE_MAX = 120,
    ASSIST_DESK_FLAGS_MAX = 3,
    ASSIST_AUDIT_ALLOWED = 1,
    ASSIST_AUDIT_REFUSED = 2,
    ASSIST_AUDIT_NOT_FOUND = 3,
    ASSIST_AUDIT_INVALID = 4,
    ASSIST_AUDIT_REASON_MAX = 15
};

enum {
    ASSIST_MANUAL_CLOSE_CANCELLED = 1,
    ASSIST_MANUAL_CLOSE_SKIPPED = 2,
    ASSIST_MANUAL_CLOSE_WRONG_CHANNEL = 3,
    ASSIST_MANUAL_CLOSE_DUPLICATE = 4,
    ASSIST_MANUAL_CLOSE_OTHER = 5
};

enum {
    ASSIST_RESULT_LIVE = 1,
    ASSIST_RESULT_FAILED = 2,
    ASSIST_RESULT_UNKNOWN = 3,
    ASSIST_RESULT_STOPPED = 4
};

enum {
    ASSIST_STOP_NONE = 0,
    ASSIST_STOP_PLAYBOOK = 1,
    ASSIST_STOP_LOCKED = 2,
    ASSIST_STOP_PRECOND = 3,
    ASSIST_STOP_SIGNIN = 4,
    ASSIST_STOP_BLOCKER = 5,
    ASSIST_STOP_CONTROL = 6,
    ASSIST_STOP_SCREEN = 7,
    ASSIST_STOP_PREVIEW = 8,
    ASSIST_STOP_GATE = 9,
    ASSIST_STOP_MODEL_BAD_REPLY = 10,
    ASSIST_STOP_IO = 11
};

enum {
    ASSIST_REJECTED_FULL = 1,
    ASSIST_REJECTED_UNAUTHORIZED = 2,
    ASSIST_REJECTED_BAD_MODE = 3,
    ASSIST_REJECTED_BAD_CHANNEL = 4,
    ASSIST_REJECTED_NO_PLAYBOOK = 5,
    ASSIST_REJECTED_NOT_FOUND = 6,
    ASSIST_REJECTED_ALREADY_CLAIMED = 7,
    ASSIST_REJECTED_WRONG_WORKER = 8,
    ASSIST_REJECTED_WRONG_LEASE = 9,
    ASSIST_REJECTED_LEASE_EXPIRED = 10,
    ASSIST_REJECTED_BAD_FIELD = 11,
    ASSIST_REJECTED_BAD_STATE = 12
};

typedef struct assist_job_opened {
    uint8_t job_id[ASSIST_ID_BYTES];
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    int64_t due_utc;
    uint32_t revision;
    uint16_t attempt;
    uint8_t channel;
    uint8_t playbook_name_bytes;
    uint8_t approval_hash[ASSIST_HASH_BYTES];
    uint8_t playbook_hash[ASSIST_HASH_BYTES];
    char playbook_name[ASSIST_PLAYBOOK_NAME_MAX];
} assist_job_opened;

typedef struct assist_job_claimed {
    uint8_t job_id[ASSIST_ID_BYTES];
    uint64_t lease_seq;
    int64_t lease_end_utc;
    uint32_t worker_id;
    uint8_t reserved[4];
} assist_job_claimed;

typedef struct assist_lease_expired {
    uint8_t job_id[ASSIST_ID_BYTES];
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint64_t lease_seq;
    int64_t expired_utc;
    uint32_t worker_id;
    uint8_t channel;
    uint8_t reserved[3];
} assist_lease_expired;

typedef struct assist_job_reported {
    uint8_t job_id[ASSIST_ID_BYTES];
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint64_t lease_seq;
    uint32_t worker_id;
    uint16_t evidence_bytes;
    uint16_t url_bytes;
    uint8_t channel;
    uint8_t result;
    uint8_t stop_reason;
    uint8_t submitted;
    uint8_t evidence_count;
    uint8_t reserved[3];
} assist_job_reported;

typedef struct assist_rejected {
    uint8_t subject[ASSIST_ID_BYTES];
    uint8_t reason;
    uint8_t reserved[7];
} assist_rejected;

typedef struct assist_playbook_set {
    uint8_t playbook_hash[ASSIST_HASH_BYTES];
    uint8_t channel;
    uint8_t name_bytes;
    uint8_t reserved[6];
} assist_playbook_set;

typedef struct assist_manual_opened {
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    int64_t due_utc;
    uint32_t revision;
    uint16_t attempt;
    uint8_t channel;
    uint8_t reserved;
    uint8_t approval_hash[ASSIST_HASH_BYTES];
} assist_manual_opened;

typedef struct assist_manual_link_recorded {
    uint8_t pub_id[ASSIST_ID_BYTES];
    int64_t recorded_utc;
    uint32_t person;
    uint16_t url_bytes;
    uint8_t channel;
    uint8_t reserved;
} assist_manual_link_recorded;

typedef struct assist_manual_closed {
    uint8_t pub_id[ASSIST_ID_BYTES];
    int64_t closed_utc;
    uint32_t person;
    uint8_t channel;
    uint8_t reason;
    uint8_t reserved[2];
} assist_manual_closed;

typedef struct assist_manual_alerted {
    uint8_t pub_id[ASSIST_ID_BYTES];
    int64_t due_utc;
    uint32_t revision;
    uint8_t channel;
    uint8_t reserved[3];
} assist_manual_alerted;

typedef struct assist_desk_caller_set {
    uint32_t person;
    uint8_t enabled;
    uint8_t reserved[3];
} assist_desk_caller_set;

typedef struct assist_desk_site_set {
    uint16_t site_id;
    uint8_t channel;
    uint8_t flags;
    uint8_t reserved[4];
} assist_desk_site_set;

typedef struct assist_desk_lease_minutes_set {
    uint32_t lease_minutes;
    uint8_t reserved[4];
} assist_desk_lease_minutes_set;

typedef struct assist_lease_renewed {
    uint8_t job_id[ASSIST_ID_BYTES];
    uint64_t lease_seq;
    int64_t lease_end_utc;
    uint32_t worker_id;
    uint8_t reserved[4];
} assist_lease_renewed;

typedef struct assist_desk_audited {
    uint8_t job_id[ASSIST_ID_BYTES];
    uint64_t call_conn;
    uint32_t person;
    uint8_t action;
    uint8_t caller;
    uint8_t outcome;
    uint8_t reason;
} assist_desk_audited;

typedef struct assist_setup_audited {
    uint8_t value_hash[ASSIST_HASH_BYTES];
    uint64_t call_conn;
    uint32_t person;
    uint16_t action;
    uint8_t caller;
    uint8_t setting_kind;
    uint8_t outcome;
    uint8_t reason;
    uint8_t reserved[6];
} assist_setup_audited;

typedef struct assist_manual_audited {
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint64_t call_conn;
    uint32_t person;
    uint8_t action;
    uint8_t caller;
    uint8_t outcome;
    uint8_t reason;
} assist_manual_audited;

typedef struct assist_desk_blob_audited {
    uint8_t job_id[ASSIST_ID_BYTES];
    uint64_t call_conn;
    uint32_t person;
    uint8_t action;
    uint8_t caller;
    uint8_t outcome;
    uint8_t reason;
} assist_desk_blob_audited;

_Static_assert(sizeof(assist_job_opened) == ASSIST_JOB_OPENED_BYTES, "assist.job_opened is 160 bytes");
_Static_assert(sizeof(assist_job_claimed) == ASSIST_JOB_CLAIMED_BYTES, "assist.job_claimed is 40 bytes");
_Static_assert(sizeof(assist_lease_expired) == ASSIST_LEASE_EXPIRED_BYTES, "assist.lease_expired is 56 bytes");
_Static_assert(sizeof(assist_job_reported) == ASSIST_JOB_REPORTED_BYTES, "assist.job_reported is 56 bytes");
_Static_assert(sizeof(assist_rejected) == ASSIST_REJECTED_BYTES, "assist.rejected is 24 bytes");
_Static_assert(sizeof(assist_playbook_set) == ASSIST_PLAYBOOK_SET_BYTES, "assist.playbook_set is 40 bytes");
_Static_assert(sizeof(assist_manual_opened) == ASSIST_MANUAL_OPENED_BYTES, "assist.manual_opened is 80 bytes");
_Static_assert(sizeof(assist_manual_link_recorded) == ASSIST_MANUAL_LINK_RECORDED_BYTES,
               "assist.manual_link_recorded is 32 bytes");
_Static_assert(sizeof(assist_manual_closed) == ASSIST_MANUAL_CLOSED_BYTES, "assist.manual_closed is 32 bytes");
_Static_assert(sizeof(assist_manual_alerted) == ASSIST_MANUAL_ALERTED_BYTES, "assist.manual_alerted is 32 bytes");
_Static_assert(sizeof(assist_desk_caller_set) == ASSIST_DESK_CALLER_SET_BYTES,
               "assist.desk_caller_set is 8 bytes");
_Static_assert(sizeof(assist_desk_site_set) == ASSIST_DESK_SITE_SET_BYTES, "assist.desk_site_set is 8 bytes");
_Static_assert(sizeof(assist_desk_lease_minutes_set) == ASSIST_DESK_LEASE_MINUTES_BYTES,
               "assist.desk_lease_minutes_set is 8 bytes");
_Static_assert(sizeof(assist_lease_renewed) == ASSIST_LEASE_RENEWED_BYTES, "assist.lease_renewed is 40 bytes");
_Static_assert(sizeof(assist_desk_audited) == ASSIST_DESK_AUDITED_BYTES, "assist.desk_audited is 32 bytes");
_Static_assert(sizeof(assist_setup_audited) == ASSIST_SETUP_AUDITED_BYTES, "assist.setup_audited is 56 bytes");
_Static_assert(sizeof(assist_manual_audited) == ASSIST_MANUAL_AUDITED_BYTES, "assist.manual_audited is 32 bytes");
_Static_assert(sizeof(assist_desk_blob_audited) == ASSIST_DESK_BLOB_AUDITED_BYTES,
               "assist.desk_blob_audited is 32 bytes");

extern const ev_entry assist_job_opened_entry;
extern const ev_entry assist_job_claimed_entry;
extern const ev_entry assist_lease_expired_entry;
extern const ev_entry assist_job_reported_entry;
extern const ev_entry assist_rejected_entry;
extern const ev_entry assist_playbook_set_entry;
extern const ev_entry assist_manual_opened_entry;
extern const ev_entry assist_manual_link_recorded_entry;
extern const ev_entry assist_manual_closed_entry;
extern const ev_entry assist_manual_alerted_entry;
extern const ev_entry assist_desk_caller_set_entry;
extern const ev_entry assist_desk_site_set_entry;
extern const ev_entry assist_desk_lease_minutes_set_entry;
extern const ev_entry assist_lease_renewed_entry;
extern const ev_entry assist_desk_audited_entry;
extern const ev_entry assist_setup_audited_entry;
extern const ev_entry assist_manual_audited_entry;
extern const ev_entry assist_desk_blob_audited_entry;
extern const declare_tool assist_desk_tool_rows[];
extern const declare_action assist_desk_action_rows[];
extern const declare_table assist_desk_tool_table;
extern const declare_table assist_desk_tools_table;
extern const ev_catalog assist_catalog;

#endif
