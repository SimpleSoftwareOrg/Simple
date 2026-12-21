#ifndef SYSTEMS_INBOX_MAIL_CATALOG_MAIL_CATALOG_H
#define SYSTEMS_INBOX_MAIL_CATALOG_MAIL_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"

enum {
    MAIL_SYSTEM_NUMBER = 8,
    MAIL_SCOPE = 1,
    MAIL_RECEIVE_MESSAGE = MAIL_SCOPE * EV_SCOPE_KINDS + 0, MAIL_MARK_SEEN = MAIL_SCOPE * EV_SCOPE_KINDS + 1,
    MAIL_MARK_ANSWERED = MAIL_SCOPE * EV_SCOPE_KINDS + 2, MAIL_MARK_DROPPED = MAIL_SCOPE * EV_SCOPE_KINDS + 3,
    MAIL_SET_RETENTION = MAIL_SCOPE * EV_SCOPE_KINDS + 4, MAIL_THREAD_OPENED = MAIL_SCOPE * EV_SCOPE_KINDS + 5,
    MAIL_MESSAGE_RECEIVED = MAIL_SCOPE * EV_SCOPE_KINDS + 6, MAIL_MESSAGE_SEEN = MAIL_SCOPE * EV_SCOPE_KINDS + 7,
    MAIL_MESSAGE_ANSWERED = MAIL_SCOPE * EV_SCOPE_KINDS + 8, MAIL_MESSAGE_DROPPED = MAIL_SCOPE * EV_SCOPE_KINDS + 9,
    MAIL_MESSAGE_REMOVED = MAIL_SCOPE * EV_SCOPE_KINDS + 10, MAIL_RETENTION_SET = MAIL_SCOPE * EV_SCOPE_KINDS + 11,
    MAIL_REJECTED = MAIL_SCOPE * EV_SCOPE_KINDS + 12, MAIL_CLOCK_TICK = MAIL_SCOPE * EV_SCOPE_KINDS + 13,
    MAIL_REPLY_DRAFT = MAIL_SCOPE * EV_SCOPE_KINDS + 14, MAIL_REPLY_EDIT = MAIL_SCOPE * EV_SCOPE_KINDS + 15,
    MAIL_REPLY_REWRITE = MAIL_SCOPE * EV_SCOPE_KINDS + 16, MAIL_REPLY_APPROVE = MAIL_SCOPE * EV_SCOPE_KINDS + 17,
    MAIL_REPLY_WITHDRAW = MAIL_SCOPE * EV_SCOPE_KINDS + 18, MAIL_REPLY_RESOLVE_UNKNOWN = MAIL_SCOPE * EV_SCOPE_KINDS + 19,
    MAIL_SET_ANSWER_WINDOW = MAIL_SCOPE * EV_SCOPE_KINDS + 20, MAIL_REPLY_DRAFTED = MAIL_SCOPE * EV_SCOPE_KINDS + 21,
    MAIL_REPLY_EDITED = MAIL_SCOPE * EV_SCOPE_KINDS + 22, MAIL_REPLY_REWRITTEN = MAIL_SCOPE * EV_SCOPE_KINDS + 23,
    MAIL_REPLY_APPROVED = MAIL_SCOPE * EV_SCOPE_KINDS + 24, MAIL_REPLY_READY = MAIL_SCOPE * EV_SCOPE_KINDS + 25,
    MAIL_REPLY_SENT = MAIL_SCOPE * EV_SCOPE_KINDS + 26, MAIL_REPLY_FAILED = MAIL_SCOPE * EV_SCOPE_KINDS + 27,
    MAIL_REPLY_UNKNOWN = MAIL_SCOPE * EV_SCOPE_KINDS + 28, MAIL_REPLY_RESOLVED = MAIL_SCOPE * EV_SCOPE_KINDS + 29,
    MAIL_REPLY_WITHDRAWN = MAIL_SCOPE * EV_SCOPE_KINDS + 30, MAIL_ANSWER_WINDOW_SET = MAIL_SCOPE * EV_SCOPE_KINDS + 31,
    MAIL_REPLY_REJECTED = MAIL_SCOPE * EV_SCOPE_KINDS + 32, MAIL_RECEIVE_WINDOW = MAIL_SCOPE * EV_SCOPE_KINDS + 33,
    MAIL_CALL_ASKED = MAIL_SCOPE * EV_SCOPE_KINDS + 34, MAIL_CALL_REPLY = MAIL_SCOPE * EV_SCOPE_KINDS + 35,
    MAIL_DECLARE_ROW = MAIL_SCOPE * EV_SCOPE_KINDS + 36, MAIL_IO_BLOB_PART = MAIL_SCOPE * EV_SCOPE_KINDS + 37,
    MAIL_IO_BLOB_CLOSE = MAIL_SCOPE * EV_SCOPE_KINDS + 38, MAIL_ACCESS_SET = MAIL_SCOPE * EV_SCOPE_KINDS + 39,
    MAIL_THREAD_ERASED = MAIL_SCOPE * EV_SCOPE_KINDS + 40, MAIL_INBOX_VIEWED = MAIL_SCOPE * EV_SCOPE_KINDS + 41,
    MAIL_INBOX_ANSWERED = MAIL_SCOPE * EV_SCOPE_KINDS + 42, MAIL_CLOCK_WAKE = MAIL_SCOPE * EV_SCOPE_KINDS + 43,
    MAIL_SETUP_VIEWED = MAIL_SCOPE * EV_SCOPE_KINDS + 44,
    MAIL_RECIPIENT_BLOB = MAIL_SCOPE * EV_SCOPE_KINDS + 45, MAIL_SEND_WANTED = MAIL_SCOPE * EV_SCOPE_KINDS + 46,
    MAIL_SEND_ENDED = MAIL_SCOPE * EV_SCOPE_KINDS + 47, MAIL_SEND_CANCEL = MAIL_SCOPE * EV_SCOPE_KINDS + 48,
    MAIL_REPLY_UNSUPPORTED = MAIL_SCOPE * EV_SCOPE_KINDS + 49,
    MAIL_SEND_REFUSED = MAIL_SCOPE * EV_SCOPE_KINDS + 50, MAIL_THREAD_LINKED = MAIL_SCOPE * EV_SCOPE_KINDS + 51,
    MAIL_THREAD_UNLINKED = MAIL_SCOPE * EV_SCOPE_KINDS + 52, MAIL_LINK_VIEWED = MAIL_SCOPE * EV_SCOPE_KINDS + 53,
    MAIL_IO_BLOB_STORED = MAIL_SCOPE * EV_SCOPE_KINDS + 59
};
enum {
    MAIL_ENTRIES = 60, MAIL_LIBRARIES = 4, MAIL_INBOX_ASK_TOOLS = 11, MAIL_INBOX_SETUP_TOOLS = 6,
    MAIL_LINK_TOOLS = 2, MAIL_INBOX_TOOLS = 19, MAIL_INBOX_OFFSET_MAX = 2048, MAIL_LINK_REASON_MAX = 128,
    MAIL_RECIPIENT_BLOB_MAX_BYTES = 64, MAIL_RECIPIENT_BLOB_LONG_MAX_BYTES = 128,
    MAIL_SEND_OUTCOME_SENT = 1, MAIL_SEND_OUTCOME_FAILED = 2, MAIL_SEND_OUTCOME_UNKNOWN = 3,
    MAIL_CANCEL_WITHDRAWN = 1, MAIL_CANCEL_EDITED = 2, MAIL_CANCEL_ERASED = 3,
    MAIL_ACTOR_REFUSE_NOT_FOUND = 1, MAIL_ACTOR_REFUSE_NOT_APPROVED = 2,
    MAIL_ACTOR_REFUSE_HASH_MISMATCH = 3, MAIL_ACTOR_REFUSE_THREAD_ERASED = 4,
    MAIL_ACTOR_REFUSE_THREAD_GONE = 5, MAIL_ACTOR_REFUSE_DISCLOSURE = 6,
    MAIL_ACTOR_REFUSE_NO_RECIPIENT = 7, MAIL_ACTOR_REFUSE_BAD_LENGTH = 8,
    MAIL_ACTOR_REFUSE_IN_FLIGHT = 9, MAIL_ACTOR_REFUSE_UNSUPPORTED = 10,
    MAIL_ACTOR_REFUSE_SWEPT = 11,
    MAIL_SETUP_OPEN_MAX_DAYS = 30, MAIL_SETUP_CLOSED_MAX_DAYS = 7, MAIL_SETUP_GRANT_MAX_S = 31536000,
    MAIL_INBOX_FILTER_PERSON = 1, MAIL_INBOX_FILTER_FROM_DAY = 2, MAIL_INBOX_FILTER_TO_DAY = 4,
    MAIL_INBOX_FILTER_MASK = 7, MAIL_ID_BYTES = 16, MAIL_HASH_BYTES = 32, MAIL_CHANNELS_MAX = 16,
    MAIL_TEXT_BYTES_MAX = 1048576, MAIL_RETENTION_MIN_DAYS = 1, MAIL_RETENTION_MAX_DAYS = 365,
    MAIL_RETENTION_OPEN_DEFAULT_DAYS = 30, MAIL_RETENTION_CLOSED_DEFAULT_DAYS = 7,
    MAIL_SECONDS_PER_DAY = 86400, MAIL_ANSWER_WINDOW_MAX_S = 31536000
};

enum {
    MAIL_RECEIVE_MESSAGE_BYTES = 136, MAIL_MARK_STATE_BYTES = 24, MAIL_RETENTION_SET_BYTES = 8,
    MAIL_THREAD_OPENED_BYTES = 32, MAIL_MESSAGE_RECEIVED_BYTES = 112, MAIL_STATE_CHANGED_BYTES = 32,
    MAIL_MESSAGE_REMOVED_BYTES = 64, MAIL_REJECTED_BYTES = 24, MAIL_REPLY_DRAFT_BYTES = 80,
    MAIL_REPLY_EDIT_BYTES = 64, MAIL_REPLY_REWRITE_BYTES = 64, MAIL_REPLY_APPROVE_BYTES = 64,
    MAIL_REPLY_WITHDRAW_BYTES = 24, MAIL_REPLY_RESOLVE_UNKNOWN_BYTES = 64, MAIL_ANSWER_WINDOW_SET_BYTES = 8,
    MAIL_REPLY_DRAFTED_BYTES = 120, MAIL_REPLY_REVISED_BYTES = 72, MAIL_REPLY_APPROVED_BYTES = 72,
    MAIL_REPLY_READY_BYTES = 120, MAIL_REPLY_SENT_BYTES = 64, MAIL_REPLY_FAILED_BYTES = 32,
    MAIL_REPLY_UNKNOWN_BYTES = 32, MAIL_REPLY_RESOLVED_BYTES = 64, MAIL_REPLY_WITHDRAWN_BYTES = 32,
    MAIL_REPLY_REJECTED_BYTES = 32, MAIL_RECEIVE_WINDOW_BYTES = 48, MAIL_ACCESS_SET_BYTES = 32,
    MAIL_THREAD_ERASED_BYTES = 32, MAIL_INBOX_VIEWED_BYTES = 40, MAIL_INBOX_ANSWERED_BYTES = 96,
    MAIL_SETUP_VIEWED_BYTES = 40, MAIL_RECIPIENT_BLOB_BYTES = 104,
    MAIL_SEND_WANTED_BYTES = 160, MAIL_SEND_ENDED_BYTES = 64,
    MAIL_SEND_CANCEL_BYTES = 24, MAIL_REPLY_UNSUPPORTED_BYTES = 32, MAIL_SEND_REFUSED_BYTES = 32,
    MAIL_THREAD_LINKED_BYTES = 32, MAIL_THREAD_UNLINKED_BYTES = 32, MAIL_LINK_VIEWED_BYTES = 40
};
enum { MAIL_LINK_ACTION_NONE = 0, MAIL_LINK_ACTION_LINK = 1, MAIL_LINK_ACTION_UNLINK = 2 };
enum { MAIL_INBOX_TOOL_LINK_THREAD_PERSON = 17, MAIL_INBOX_TOOL_UNLINK_THREAD_PERSON = 18 };

enum {
    MAIL_SETUP_ACTION_NONE = 0, MAIL_SETUP_ACTION_SETTINGS = 1, MAIL_SETUP_ACTION_ACCESS_GRANT = 2,
    MAIL_SETUP_ACTION_ACCESS_REVOKE = 3, MAIL_SETUP_ACTION_WINDOW_SET = 4,
    MAIL_SETUP_ACTION_RETENTION_SET = 5, MAIL_SETUP_ACTION_ERASE_THREAD = 6
};

enum {
    MAIL_INBOX_TOOL_SETTINGS = 11, MAIL_INBOX_TOOL_ACCESS_GRANT = 12,
    MAIL_INBOX_TOOL_ACCESS_REVOKE = 13, MAIL_INBOX_TOOL_WINDOW_SET = 14,
    MAIL_INBOX_TOOL_RETENTION_SET = 15, MAIL_INBOX_TOOL_ERASE_THREAD = 16
};

enum {
    MAIL_INBOX_ACTION_NONE = 0, MAIL_INBOX_ACTION_WAITING = 1, MAIL_INBOX_ACTION_GET = 2,
    MAIL_INBOX_ACTION_SEEN = 3, MAIL_INBOX_ACTION_DISMISS = 4, MAIL_INBOX_ACTION_REPLY_DRAFT = 5,
    MAIL_INBOX_ACTION_REPLY_DRAFT_MODEL = 6, MAIL_INBOX_ACTION_REPLY_REWRITE = 7,
    MAIL_INBOX_ACTION_REPLY_APPROVE = 8, MAIL_INBOX_ACTION_REPLY_WITHDRAW = 9,
    MAIL_INBOX_ACTION_REPLY_RESOLVE = 10, MAIL_INBOX_ACTION_AUDIT = 11
};

enum {
    MAIL_INBOX_TOOL_WAITING = 0, MAIL_INBOX_TOOL_GET = 1, MAIL_INBOX_TOOL_SEEN = 2,
    MAIL_INBOX_TOOL_DISMISS = 3, MAIL_INBOX_TOOL_REPLY_DRAFT = 4, MAIL_INBOX_TOOL_REPLY_DRAFT_MODEL = 5,
    MAIL_INBOX_TOOL_REPLY_REWRITE = 6, MAIL_INBOX_TOOL_REPLY_APPROVE = 7,
    MAIL_INBOX_TOOL_REPLY_WITHDRAW = 8, MAIL_INBOX_TOOL_REPLY_RESOLVE = 9, MAIL_INBOX_TOOL_AUDIT = 10
};

enum {
    MAIL_INBOX_AUDIT_ALLOWED = 1, MAIL_INBOX_AUDIT_REFUSED = 2,
    MAIL_INBOX_AUDIT_NOT_FOUND = 3, MAIL_INBOX_AUDIT_INVALID = 4
};

enum {
    MAIL_INBOX_OUTCOME_ALLOWED = 1, MAIL_INBOX_OUTCOME_REFUSED = 2, MAIL_INBOX_OUTCOME_NOT_FOUND = 3,
    MAIL_INBOX_OUTCOME_INVALID = 4, MAIL_INBOX_OUTCOME_UNCHANGED = 5, MAIL_INBOX_OUTCOME_BROKEN = 6,
    MAIL_INBOX_OUTCOME_UNKNOWN_TOOL = 7, MAIL_INBOX_OUTCOME_OWNER_ONLY = 8
};

enum { MAIL_INBOX_SHOW_NONE = 0, MAIL_INBOX_SHOW_ALLOWED = 1, MAIL_INBOX_SHOW_REFUSED = 2 };
enum { MAIL_AUTHOR_PERSON = 1, MAIL_AUTHOR_MODEL = 2 };

enum {
    MAIL_REPLY_STATE_EMPTY = 0, MAIL_REPLY_STATE_DRAFTED = 1, MAIL_REPLY_STATE_APPROVED = 2,
    MAIL_REPLY_STATE_READY = 3, MAIL_REPLY_STATE_SENT = 4, MAIL_REPLY_STATE_FAILED = 5,
    MAIL_REPLY_STATE_UNKNOWN = 6, MAIL_REPLY_STATE_WITHDRAWN = 7
};

enum { MAIL_RESOLVE_SENT = 1, MAIL_RESOLVE_NOT_SENT = 2 };
enum { MAIL_REPLY_UNK_RESTART = 1, MAIL_REPLY_UNK_LOST = 2, MAIL_REPLY_UNK_TIMEOUT = 3, MAIL_REPLY_UNK_BAD_ANSWER = 4, MAIL_REPLY_UNK_LEASE = 5 };

enum {
    MAIL_REPLY_REJECT_FULL = 1, MAIL_REPLY_REJECT_NOT_FOUND = 2, MAIL_REPLY_REJECT_THREAD_UNKNOWN = 3,
    MAIL_REPLY_REJECT_BAD_INPUT = 4, MAIL_REPLY_REJECT_BAD_HASH = 5, MAIL_REPLY_REJECT_BAD_CHANNEL = 6,
    MAIL_REPLY_REJECT_BAD_AUTHOR = 7, MAIL_REPLY_REJECT_PERSON_REQUIRED = 8, MAIL_REPLY_REJECT_BAD_TRANSITION = 9,
    MAIL_REPLY_REJECT_HASH_MISMATCH = 10, MAIL_REPLY_REJECT_SAME_HASH = 11, MAIL_REPLY_REJECT_WINDOW_CLOSED = 12,
    MAIL_REPLY_REJECT_IN_FLIGHT = 13, MAIL_REPLY_REJECT_UNKNOWN_LOCKED = 14, MAIL_REPLY_REJECT_BAD_WINDOW = 15,
    MAIL_REPLY_REJECT_DUPLICATE = 16, MAIL_REPLY_REJECT_RECORD_WINDOW_CLOSED = 17
};

enum { MAIL_STATE_EMPTY = 0, MAIL_STATE_NEW = 1, MAIL_STATE_SEEN = 2, MAIL_STATE_ANSWERED = 3, MAIL_STATE_DROPPED = 4, MAIL_STATE_REMOVED = 5 };
enum { MAIL_REMOVE_NONE = 0, MAIL_REMOVE_OPEN_RETENTION = 1, MAIL_REMOVE_CLOSED_RETENTION = 2 };

enum {
    MAIL_REJECT_FULL = 1, MAIL_REJECT_BAD_CHANNEL = 2, MAIL_REJECT_BAD_HASH = 3, MAIL_REJECT_BAD_RETENTION = 4,
    MAIL_REJECT_BAD_TRANSITION = 5, MAIL_REJECT_NOT_FOUND = 6, MAIL_REJECT_BAD_INPUT = 7
};

typedef struct mail_receive_message {
    uint8_t ext_id_hash[MAIL_HASH_BYTES];
    uint8_t thread_key_hash[MAIL_HASH_BYTES];
    uint8_t text_hash[MAIL_HASH_BYTES];
    uint8_t sender_hash[MAIL_HASH_BYTES];
    uint32_t text_bytes;
    uint8_t channel;
    uint8_t reserved[3];
} mail_receive_message;

typedef struct mail_mark_state {
    uint8_t message_id[MAIL_ID_BYTES];
    uint32_t person;
    uint8_t reserved[4];
} mail_mark_state;

typedef struct mail_retention_set {
    uint16_t open_days;
    uint16_t closed_days;
    uint8_t channel;
    uint8_t reserved[3];
} mail_retention_set;

typedef struct mail_thread_opened {
    uint8_t thread_id[MAIL_ID_BYTES];
    int64_t opened_utc;
    uint8_t channel;
    uint8_t reserved[7];
} mail_thread_opened;

typedef struct mail_message_received {
    uint8_t message_id[MAIL_ID_BYTES];
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t text_hash[MAIL_HASH_BYTES];
    uint8_t sender_hash[MAIL_HASH_BYTES];
    int64_t received_utc;
    uint32_t text_bytes;
    uint8_t channel;
    uint8_t reserved[3];
} mail_message_received;

typedef struct mail_state_changed {
    uint8_t message_id[MAIL_ID_BYTES];
    int64_t changed_utc;
    uint32_t person;
    uint8_t channel;
    uint8_t reserved[3];
} mail_state_changed;

typedef struct mail_message_removed {
    uint8_t message_id[MAIL_ID_BYTES];
    uint8_t blob_hash[MAIL_HASH_BYTES];
    int64_t removed_utc;
    uint8_t channel;
    uint8_t reason;
    uint8_t reserved[6];
} mail_message_removed;

typedef struct mail_rejected {
    uint8_t subject[MAIL_ID_BYTES];
    uint8_t reason;
    uint8_t reserved[7];
} mail_rejected;

typedef struct mail_reply_draft {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t text_hash[MAIL_HASH_BYTES];
    uint8_t nonce[MAIL_ID_BYTES];
    uint32_t text_bytes;
    uint32_t person;
    uint8_t author_kind;
    uint8_t reserved[7];
} mail_reply_draft;

typedef struct mail_reply_edit {
    uint8_t reply_id[MAIL_ID_BYTES];
    uint8_t text_hash[MAIL_HASH_BYTES];
    uint32_t text_bytes;
    uint32_t person;
    uint8_t author_kind;
    uint8_t reserved[7];
} mail_reply_edit;

typedef struct mail_reply_rewrite {
    uint8_t reply_id[MAIL_ID_BYTES];
    uint8_t text_hash[MAIL_HASH_BYTES];
    uint32_t text_bytes;
    uint32_t person;
    uint8_t reserved[8];
} mail_reply_rewrite;

typedef struct mail_reply_approve {
    uint8_t reply_id[MAIL_ID_BYTES];
    uint8_t expected_hash[MAIL_HASH_BYTES];
    uint32_t revision;
    uint32_t person;
    uint8_t reserved[8];
} mail_reply_approve;

typedef struct mail_reply_withdraw {
    uint8_t reply_id[MAIL_ID_BYTES];
    uint32_t person;
    uint8_t reserved[4];
} mail_reply_withdraw;

typedef struct mail_reply_resolve_unknown {
    uint8_t reply_id[MAIL_ID_BYTES];
    uint8_t far_id_hash[MAIL_HASH_BYTES];
    uint32_t person;
    uint8_t resolution;
    uint8_t reserved[11];
} mail_reply_resolve_unknown;

typedef struct mail_answer_window_set {
    uint32_t window_s;
    uint8_t channel;
    uint8_t reserved[3];
} mail_answer_window_set;

typedef struct mail_reply_drafted {
    uint8_t reply_id[MAIL_ID_BYTES];
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t recipient_mark_hash[MAIL_HASH_BYTES];
    uint8_t text_hash[MAIL_HASH_BYTES];
    int64_t created_utc;
    uint32_t text_bytes;
    uint32_t person;
    uint8_t channel;
    uint8_t author_kind;
    uint8_t disclosure;
    uint8_t reserved[5];
} mail_reply_drafted;

typedef struct mail_reply_revised {
    uint8_t reply_id[MAIL_ID_BYTES];
    uint8_t text_hash[MAIL_HASH_BYTES];
    int64_t changed_utc;
    uint32_t revision;
    uint32_t text_bytes;
    uint32_t person;
    uint8_t author_kind;
    uint8_t disclosure;
    uint8_t reserved[2];
} mail_reply_revised;

typedef struct mail_reply_approved {
    uint8_t reply_id[MAIL_ID_BYTES];
    uint8_t approved_hash[MAIL_HASH_BYTES];
    int64_t approved_utc;
    uint32_t revision;
    uint32_t person;
    uint8_t disclosure;
    uint8_t reserved[7];
} mail_reply_approved;

typedef struct mail_reply_ready {
    uint8_t reply_id[MAIL_ID_BYTES];
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t recipient_mark_hash[MAIL_HASH_BYTES];
    uint8_t text_hash[MAIL_HASH_BYTES];
    int64_t ready_utc;
    uint32_t revision;
    uint32_t text_bytes;
    uint32_t approved_by;
    uint8_t channel;
    uint8_t disclosure;
    uint8_t reserved[2];
} mail_reply_ready;

typedef struct mail_reply_sent {
    uint8_t reply_id[MAIL_ID_BYTES];
    uint8_t far_id_hash[MAIL_HASH_BYTES];
    int64_t sent_utc;
    uint8_t reserved[8];
} mail_reply_sent;

typedef struct mail_reply_failed {
    uint8_t reply_id[MAIL_ID_BYTES];
    int64_t failed_utc;
    uint8_t reason;
    uint8_t reserved[7];
} mail_reply_failed;

typedef struct mail_reply_unknown {
    uint8_t reply_id[MAIL_ID_BYTES];
    int64_t unknown_utc;
    uint8_t reason;
    uint8_t reserved[7];
} mail_reply_unknown;

typedef struct mail_reply_resolved {
    uint8_t reply_id[MAIL_ID_BYTES];
    uint8_t far_id_hash[MAIL_HASH_BYTES];
    int64_t resolved_utc;
    uint32_t person;
    uint8_t resolution;
    uint8_t reserved[3];
} mail_reply_resolved;

typedef struct mail_reply_withdrawn {
    uint8_t reply_id[MAIL_ID_BYTES];
    int64_t withdrawn_utc;
    uint32_t person;
    uint8_t reserved[4];
} mail_reply_withdrawn;

typedef struct mail_reply_rejected {
    uint8_t subject[MAIL_ID_BYTES];
    int64_t detail_utc;
    uint8_t reason;
    uint8_t reserved[7];
} mail_reply_rejected;

typedef struct mail_receive_window {
    uint8_t ext_id_hash[MAIL_HASH_BYTES];
    int64_t window_closes_utc;
    uint8_t channel;
    uint8_t reserved[7];
} mail_receive_window;

typedef struct mail_access_set {
    uint8_t thread_id[MAIL_ID_BYTES];
    int64_t end_utc;
    uint32_t person;
    uint8_t enabled;
    uint8_t reserved[3];
} mail_access_set;

typedef struct mail_thread_erased {
    uint8_t thread_id[MAIL_ID_BYTES];
    int64_t erased_utc;
    uint32_t person;
    uint8_t reserved[4];
} mail_thread_erased;

typedef struct mail_inbox_viewed {
    uint64_t conn;
    uint8_t thread_id[MAIL_ID_BYTES];
    uint32_t person;
    uint16_t items;
    uint8_t action;
    uint8_t outcome;
    uint8_t caller;
    uint8_t reserved[7];
} mail_inbox_viewed;

typedef struct mail_setup_viewed {
    uint64_t conn;
    uint8_t thread_id[MAIL_ID_BYTES];
    uint32_t person;
    uint16_t items;
    uint8_t action;
    uint8_t outcome;
    uint8_t caller;
    uint8_t reserved[7];
} mail_setup_viewed;

typedef struct mail_inbox_answered {
    call_request call;
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    int64_t detail_utc;
    uint32_t offset;
    uint16_t items;
    uint8_t action;
    uint8_t outcome;
    uint8_t reply_reason;
    uint8_t audit_show;
    uint8_t audit_filter_action;
    uint8_t audit_filter_flags;
    uint32_t audit_filter_person;
    int32_t from_day;
    int32_t to_day;
} mail_inbox_answered;

typedef struct mail_recipient_blob {
    uint8_t thread_key_hash[MAIL_HASH_BYTES]; uint8_t recipient_mark_hash[MAIL_HASH_BYTES]; uint8_t blob_hash[MAIL_HASH_BYTES];
    uint32_t blob_bytes; uint8_t channel; uint8_t reserved[3];
} mail_recipient_blob;
typedef struct mail_send_wanted {
    uint64_t send_seq;
    uint8_t reply_id[MAIL_ID_BYTES]; uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t recipient_blob_hash[MAIL_HASH_BYTES]; uint8_t text_hash[MAIL_HASH_BYTES]; uint8_t recipient_mark_hash[MAIL_HASH_BYTES];
    uint32_t revision; uint32_t text_bytes; uint32_t recipient_blob_bytes; uint32_t approved_by;
    uint8_t channel; uint8_t disclosure; uint8_t reserved[6];
} mail_send_wanted;
typedef struct mail_send_ended {
    uint8_t reply_id[MAIL_ID_BYTES]; uint8_t far_id_hash[MAIL_HASH_BYTES];
    int64_t ended_utc; uint16_t http_status; uint8_t outcome; uint8_t reason; uint8_t reserved[4];
} mail_send_ended;
typedef struct mail_send_cancel { uint8_t reply_id[MAIL_ID_BYTES]; uint8_t reason; uint8_t reserved[7]; } mail_send_cancel;
typedef struct mail_reply_unsupported {
    uint8_t reply_id[MAIL_ID_BYTES]; int64_t detail_utc; uint8_t channel; uint8_t reserved[7];
} mail_reply_unsupported;
typedef struct mail_send_refused {
    uint8_t reply_id[MAIL_ID_BYTES]; int64_t detail_utc; uint8_t reason; uint8_t reserved[7];
} mail_send_refused;
typedef struct mail_thread_linked {
    uint8_t thread_id[MAIL_ID_BYTES]; int64_t linked_utc; uint32_t person_id; uint32_t linked_by;
} mail_thread_linked;
typedef struct mail_thread_unlinked {
    uint8_t thread_id[MAIL_ID_BYTES]; int64_t unlinked_utc; uint32_t person_id; uint32_t unlinked_by;
} mail_thread_unlinked;
typedef struct mail_link_viewed {
    uint64_t conn; uint8_t thread_id[MAIL_ID_BYTES]; uint32_t person; uint16_t items;
    uint8_t action; uint8_t outcome; uint8_t caller; uint8_t reserved[7];
} mail_link_viewed;
_Static_assert(sizeof(mail_receive_message) == MAIL_RECEIVE_MESSAGE_BYTES, "136");
_Static_assert(sizeof(mail_mark_state) == MAIL_MARK_STATE_BYTES, "24");
_Static_assert(sizeof(mail_retention_set) == MAIL_RETENTION_SET_BYTES, "8");
_Static_assert(sizeof(mail_thread_opened) == MAIL_THREAD_OPENED_BYTES, "32");
_Static_assert(sizeof(mail_message_received) == MAIL_MESSAGE_RECEIVED_BYTES, "112");
_Static_assert(sizeof(mail_state_changed) == MAIL_STATE_CHANGED_BYTES, "32");
_Static_assert(sizeof(mail_message_removed) == MAIL_MESSAGE_REMOVED_BYTES, "64"); _Static_assert(sizeof(mail_rejected) == MAIL_REJECTED_BYTES, "24");
_Static_assert(sizeof(mail_reply_draft) == MAIL_REPLY_DRAFT_BYTES, "80"); _Static_assert(sizeof(mail_reply_edit) == MAIL_REPLY_EDIT_BYTES, "64");
_Static_assert(sizeof(mail_reply_rewrite) == MAIL_REPLY_REWRITE_BYTES, "64"); _Static_assert(sizeof(mail_reply_approve) == MAIL_REPLY_APPROVE_BYTES, "64");
_Static_assert(sizeof(mail_reply_withdraw) == MAIL_REPLY_WITHDRAW_BYTES, "24");
_Static_assert(sizeof(mail_reply_resolve_unknown) == MAIL_REPLY_RESOLVE_UNKNOWN_BYTES, "64");
_Static_assert(sizeof(mail_answer_window_set) == MAIL_ANSWER_WINDOW_SET_BYTES, "8");
_Static_assert(sizeof(mail_reply_drafted) == MAIL_REPLY_DRAFTED_BYTES, "120"); _Static_assert(sizeof(mail_reply_revised) == MAIL_REPLY_REVISED_BYTES, "72");
_Static_assert(sizeof(mail_reply_approved) == MAIL_REPLY_APPROVED_BYTES, "72"); _Static_assert(sizeof(mail_reply_ready) == MAIL_REPLY_READY_BYTES, "120");
_Static_assert(sizeof(mail_reply_sent) == MAIL_REPLY_SENT_BYTES, "64"); _Static_assert(sizeof(mail_reply_failed) == MAIL_REPLY_FAILED_BYTES, "32");
_Static_assert(sizeof(mail_reply_unknown) == MAIL_REPLY_UNKNOWN_BYTES, "32"); _Static_assert(sizeof(mail_reply_resolved) == MAIL_REPLY_RESOLVED_BYTES, "64");
_Static_assert(sizeof(mail_reply_withdrawn) == MAIL_REPLY_WITHDRAWN_BYTES, "32");
_Static_assert(sizeof(mail_reply_rejected) == MAIL_REPLY_REJECTED_BYTES, "32");
_Static_assert(sizeof(mail_receive_window) == MAIL_RECEIVE_WINDOW_BYTES, "48"); _Static_assert(sizeof(mail_access_set) == MAIL_ACCESS_SET_BYTES, "32");
_Static_assert(sizeof(mail_thread_erased) == MAIL_THREAD_ERASED_BYTES, "32"); _Static_assert(sizeof(mail_inbox_viewed) == MAIL_INBOX_VIEWED_BYTES, "40");
_Static_assert(sizeof(mail_setup_viewed) == MAIL_SETUP_VIEWED_BYTES, "40"); _Static_assert(sizeof(mail_inbox_answered) == MAIL_INBOX_ANSWERED_BYTES, "96");
_Static_assert(sizeof(mail_recipient_blob) == MAIL_RECIPIENT_BLOB_BYTES, "104"); _Static_assert(sizeof(mail_send_wanted) == MAIL_SEND_WANTED_BYTES, "160");
_Static_assert(sizeof(mail_send_ended) == MAIL_SEND_ENDED_BYTES, "64"); _Static_assert(sizeof(mail_send_cancel) == MAIL_SEND_CANCEL_BYTES, "24");
_Static_assert(sizeof(mail_reply_unsupported) == MAIL_REPLY_UNSUPPORTED_BYTES, "32");
_Static_assert(sizeof(mail_send_refused) == MAIL_SEND_REFUSED_BYTES, "32");
_Static_assert(sizeof(mail_thread_linked) == MAIL_THREAD_LINKED_BYTES, "32"); _Static_assert(sizeof(mail_thread_unlinked) == MAIL_THREAD_UNLINKED_BYTES, "32");
_Static_assert(sizeof(mail_link_viewed) == MAIL_LINK_VIEWED_BYTES, "40");
extern const ev_entry mail_receive_message_entry, mail_mark_seen_entry, mail_mark_answered_entry, mail_mark_dropped_entry;
extern const ev_entry mail_set_retention_entry, mail_thread_opened_entry, mail_message_received_entry, mail_message_seen_entry;
extern const ev_entry mail_message_answered_entry, mail_message_dropped_entry, mail_message_removed_entry, mail_retention_set_entry;
extern const ev_entry mail_rejected_entry, mail_reply_draft_entry, mail_reply_edit_entry, mail_reply_rewrite_entry;
extern const ev_entry mail_reply_approve_entry, mail_reply_withdraw_entry, mail_reply_resolve_unknown_entry, mail_set_answer_window_entry;
extern const ev_entry mail_reply_drafted_entry, mail_reply_edited_entry, mail_reply_rewritten_entry, mail_reply_approved_entry;
extern const ev_entry mail_reply_ready_entry, mail_reply_sent_entry, mail_reply_failed_entry, mail_reply_unknown_entry;
extern const ev_entry mail_reply_resolved_entry, mail_reply_withdrawn_entry, mail_answer_window_set_entry, mail_reply_rejected_entry;
extern const ev_entry mail_receive_window_entry, mail_access_set_entry, mail_thread_erased_entry, mail_inbox_viewed_entry;
extern const ev_entry mail_setup_viewed_entry, mail_inbox_answered_entry, mail_recipient_blob_entry, mail_send_wanted_entry;
extern const ev_entry mail_send_ended_entry, mail_send_cancel_entry, mail_reply_unsupported_entry, mail_send_refused_entry;
extern const ev_entry mail_thread_linked_entry, mail_thread_unlinked_entry, mail_link_viewed_entry;
extern const declare_tool mail_inbox_rows[];
extern const declare_table mail_inbox_table;
extern const ev_catalog mail_catalog;
#include "systems/inbox/mail/catalog/mail_catalog_long.h"
#endif
