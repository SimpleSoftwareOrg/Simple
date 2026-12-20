#ifndef SYSTEMS_INBOX_MAIL_CATALOG_MAIL_CATALOG_H
#define SYSTEMS_INBOX_MAIL_CATALOG_MAIL_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    MAIL_SYSTEM_NUMBER = 8,
    MAIL_SCOPE = 1,
    MAIL_RECEIVE_MESSAGE = MAIL_SCOPE * EV_SCOPE_KINDS + 0,
    MAIL_MARK_SEEN = MAIL_SCOPE * EV_SCOPE_KINDS + 1,
    MAIL_MARK_ANSWERED = MAIL_SCOPE * EV_SCOPE_KINDS + 2,
    MAIL_MARK_DROPPED = MAIL_SCOPE * EV_SCOPE_KINDS + 3,
    MAIL_SET_RETENTION = MAIL_SCOPE * EV_SCOPE_KINDS + 4,
    MAIL_THREAD_OPENED = MAIL_SCOPE * EV_SCOPE_KINDS + 5,
    MAIL_MESSAGE_RECEIVED = MAIL_SCOPE * EV_SCOPE_KINDS + 6,
    MAIL_MESSAGE_SEEN = MAIL_SCOPE * EV_SCOPE_KINDS + 7,
    MAIL_MESSAGE_ANSWERED = MAIL_SCOPE * EV_SCOPE_KINDS + 8,
    MAIL_MESSAGE_DROPPED = MAIL_SCOPE * EV_SCOPE_KINDS + 9,
    MAIL_MESSAGE_REMOVED = MAIL_SCOPE * EV_SCOPE_KINDS + 10,
    MAIL_RETENTION_SET = MAIL_SCOPE * EV_SCOPE_KINDS + 11,
    MAIL_REJECTED = MAIL_SCOPE * EV_SCOPE_KINDS + 12,
    MAIL_CLOCK_TICK = MAIL_SCOPE * EV_SCOPE_KINDS + 13,
    MAIL_REPLY_DRAFT = MAIL_SCOPE * EV_SCOPE_KINDS + 14,
    MAIL_REPLY_EDIT = MAIL_SCOPE * EV_SCOPE_KINDS + 15,
    MAIL_REPLY_REWRITE = MAIL_SCOPE * EV_SCOPE_KINDS + 16,
    MAIL_REPLY_APPROVE = MAIL_SCOPE * EV_SCOPE_KINDS + 17,
    MAIL_REPLY_WITHDRAW = MAIL_SCOPE * EV_SCOPE_KINDS + 18,
    MAIL_REPLY_RESOLVE_UNKNOWN = MAIL_SCOPE * EV_SCOPE_KINDS + 19,
    MAIL_SET_ANSWER_WINDOW = MAIL_SCOPE * EV_SCOPE_KINDS + 20,
    MAIL_REPLY_DRAFTED = MAIL_SCOPE * EV_SCOPE_KINDS + 21,
    MAIL_REPLY_EDITED = MAIL_SCOPE * EV_SCOPE_KINDS + 22,
    MAIL_REPLY_REWRITTEN = MAIL_SCOPE * EV_SCOPE_KINDS + 23,
    MAIL_REPLY_APPROVED = MAIL_SCOPE * EV_SCOPE_KINDS + 24,
    MAIL_REPLY_READY = MAIL_SCOPE * EV_SCOPE_KINDS + 25,
    MAIL_REPLY_SENT = MAIL_SCOPE * EV_SCOPE_KINDS + 26,
    MAIL_REPLY_FAILED = MAIL_SCOPE * EV_SCOPE_KINDS + 27,
    MAIL_REPLY_UNKNOWN = MAIL_SCOPE * EV_SCOPE_KINDS + 28,
    MAIL_REPLY_RESOLVED = MAIL_SCOPE * EV_SCOPE_KINDS + 29,
    MAIL_REPLY_WITHDRAWN = MAIL_SCOPE * EV_SCOPE_KINDS + 30,
    MAIL_ANSWER_WINDOW_SET = MAIL_SCOPE * EV_SCOPE_KINDS + 31,
    MAIL_REPLY_REJECTED = MAIL_SCOPE * EV_SCOPE_KINDS + 32,
    MAIL_RECEIVE_WINDOW = MAIL_SCOPE * EV_SCOPE_KINDS + 33
};

enum {
    MAIL_ENTRIES = 34,
    MAIL_LIBRARIES = 1,
    MAIL_ID_BYTES = 16,
    MAIL_HASH_BYTES = 32,
    MAIL_CHANNELS_MAX = 16,
    MAIL_TEXT_BYTES_MAX = 1048576,
    MAIL_RETENTION_MIN_DAYS = 1,
    MAIL_RETENTION_MAX_DAYS = 365,
    MAIL_RETENTION_OPEN_DEFAULT_DAYS = 30,
    MAIL_RETENTION_CLOSED_DEFAULT_DAYS = 7,
    MAIL_SECONDS_PER_DAY = 86400,
    MAIL_ANSWER_WINDOW_MAX_S = 31536000
};

enum {
    MAIL_RECEIVE_MESSAGE_BYTES = 136,
    MAIL_MARK_STATE_BYTES = 24,
    MAIL_RETENTION_SET_BYTES = 8,
    MAIL_THREAD_OPENED_BYTES = 32,
    MAIL_MESSAGE_RECEIVED_BYTES = 112,
    MAIL_STATE_CHANGED_BYTES = 32,
    MAIL_MESSAGE_REMOVED_BYTES = 64,
    MAIL_REJECTED_BYTES = 24,
    MAIL_REPLY_DRAFT_BYTES = 80,
    MAIL_REPLY_EDIT_BYTES = 64,
    MAIL_REPLY_REWRITE_BYTES = 64,
    MAIL_REPLY_APPROVE_BYTES = 64,
    MAIL_REPLY_WITHDRAW_BYTES = 24,
    MAIL_REPLY_RESOLVE_UNKNOWN_BYTES = 64,
    MAIL_ANSWER_WINDOW_SET_BYTES = 8,
    MAIL_REPLY_DRAFTED_BYTES = 120,
    MAIL_REPLY_REVISED_BYTES = 72,
    MAIL_REPLY_APPROVED_BYTES = 72,
    MAIL_REPLY_READY_BYTES = 120,
    MAIL_REPLY_SENT_BYTES = 64,
    MAIL_REPLY_FAILED_BYTES = 32,
    MAIL_REPLY_UNKNOWN_BYTES = 32,
    MAIL_REPLY_RESOLVED_BYTES = 64,
    MAIL_REPLY_WITHDRAWN_BYTES = 32,
    MAIL_REPLY_REJECTED_BYTES = 32,
    MAIL_RECEIVE_WINDOW_BYTES = 48
};

enum {
    MAIL_AUTHOR_PERSON = 1,
    MAIL_AUTHOR_MODEL = 2
};

enum {
    MAIL_REPLY_STATE_EMPTY = 0,
    MAIL_REPLY_STATE_DRAFTED = 1,
    MAIL_REPLY_STATE_APPROVED = 2,
    MAIL_REPLY_STATE_READY = 3,
    MAIL_REPLY_STATE_SENT = 4,
    MAIL_REPLY_STATE_FAILED = 5,
    MAIL_REPLY_STATE_UNKNOWN = 6,
    MAIL_REPLY_STATE_WITHDRAWN = 7
};

enum {
    MAIL_RESOLVE_SENT = 1,
    MAIL_RESOLVE_NOT_SENT = 2
};

enum {
    MAIL_REPLY_FAIL_REFUSED = 1,
    MAIL_REPLY_FAIL_UNREACHABLE = 2,
    MAIL_REPLY_FAIL_BAD_CONFIG = 3,
    MAIL_REPLY_FAIL_NOT_SENT = 4
};

enum {
    MAIL_REPLY_UNK_RESTART = 1,
    MAIL_REPLY_UNK_LOST = 2,
    MAIL_REPLY_UNK_TIMEOUT = 3,
    MAIL_REPLY_UNK_BAD_ANSWER = 4,
    MAIL_REPLY_UNK_LEASE = 5
};

enum {
    MAIL_REPLY_REJECT_FULL = 1,
    MAIL_REPLY_REJECT_NOT_FOUND = 2,
    MAIL_REPLY_REJECT_THREAD_UNKNOWN = 3,
    MAIL_REPLY_REJECT_BAD_INPUT = 4,
    MAIL_REPLY_REJECT_BAD_HASH = 5,
    MAIL_REPLY_REJECT_BAD_CHANNEL = 6,
    MAIL_REPLY_REJECT_BAD_AUTHOR = 7,
    MAIL_REPLY_REJECT_PERSON_REQUIRED = 8,
    MAIL_REPLY_REJECT_BAD_TRANSITION = 9,
    MAIL_REPLY_REJECT_HASH_MISMATCH = 10,
    MAIL_REPLY_REJECT_SAME_HASH = 11,
    MAIL_REPLY_REJECT_WINDOW_CLOSED = 12,
    MAIL_REPLY_REJECT_IN_FLIGHT = 13,
    MAIL_REPLY_REJECT_UNKNOWN_LOCKED = 14,
    MAIL_REPLY_REJECT_BAD_WINDOW = 15,
    MAIL_REPLY_REJECT_DUPLICATE = 16,
    MAIL_REPLY_REJECT_RECORD_WINDOW_CLOSED = 17
};

enum {
    MAIL_STATE_EMPTY = 0,
    MAIL_STATE_NEW = 1,
    MAIL_STATE_SEEN = 2,
    MAIL_STATE_ANSWERED = 3,
    MAIL_STATE_DROPPED = 4,
    MAIL_STATE_REMOVED = 5
};

enum {
    MAIL_REMOVE_NONE = 0,
    MAIL_REMOVE_OPEN_RETENTION = 1,
    MAIL_REMOVE_CLOSED_RETENTION = 2
};

enum {
    MAIL_REJECT_FULL = 1,
    MAIL_REJECT_BAD_CHANNEL = 2,
    MAIL_REJECT_BAD_HASH = 3,
    MAIL_REJECT_BAD_RETENTION = 4,
    MAIL_REJECT_BAD_TRANSITION = 5,
    MAIL_REJECT_NOT_FOUND = 6,
    MAIL_REJECT_BAD_INPUT = 7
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

_Static_assert(sizeof(mail_receive_message) == MAIL_RECEIVE_MESSAGE_BYTES, "mail.receive_message is 136 bytes");
_Static_assert(sizeof(mail_mark_state) == MAIL_MARK_STATE_BYTES, "mail.mark_state is 24 bytes");
_Static_assert(sizeof(mail_retention_set) == MAIL_RETENTION_SET_BYTES, "mail.retention_set is 8 bytes");
_Static_assert(sizeof(mail_thread_opened) == MAIL_THREAD_OPENED_BYTES, "mail.thread_opened is 32 bytes");
_Static_assert(sizeof(mail_message_received) == MAIL_MESSAGE_RECEIVED_BYTES, "mail.message_received is 112 bytes");
_Static_assert(sizeof(mail_state_changed) == MAIL_STATE_CHANGED_BYTES, "mail.state_changed is 32 bytes");
_Static_assert(sizeof(mail_message_removed) == MAIL_MESSAGE_REMOVED_BYTES, "mail.message_removed is 64 bytes");
_Static_assert(sizeof(mail_rejected) == MAIL_REJECTED_BYTES, "mail.rejected is 24 bytes");
_Static_assert(sizeof(mail_reply_draft) == MAIL_REPLY_DRAFT_BYTES, "mail.reply_draft is 80 bytes");
_Static_assert(sizeof(mail_reply_edit) == MAIL_REPLY_EDIT_BYTES, "mail.reply_edit is 64 bytes");
_Static_assert(sizeof(mail_reply_rewrite) == MAIL_REPLY_REWRITE_BYTES, "mail.reply_rewrite is 64 bytes");
_Static_assert(sizeof(mail_reply_approve) == MAIL_REPLY_APPROVE_BYTES, "mail.reply_approve is 64 bytes");
_Static_assert(sizeof(mail_reply_withdraw) == MAIL_REPLY_WITHDRAW_BYTES, "mail.reply_withdraw is 24 bytes");
_Static_assert(sizeof(mail_reply_resolve_unknown) == MAIL_REPLY_RESOLVE_UNKNOWN_BYTES,
               "mail.reply_resolve_unknown is 64 bytes");
_Static_assert(sizeof(mail_answer_window_set) == MAIL_ANSWER_WINDOW_SET_BYTES,
               "mail.answer_window_set is 8 bytes");
_Static_assert(sizeof(mail_reply_drafted) == MAIL_REPLY_DRAFTED_BYTES, "mail.reply_drafted is 120 bytes");
_Static_assert(sizeof(mail_reply_revised) == MAIL_REPLY_REVISED_BYTES, "mail.reply_revised is 72 bytes");
_Static_assert(sizeof(mail_reply_approved) == MAIL_REPLY_APPROVED_BYTES, "mail.reply_approved is 72 bytes");
_Static_assert(sizeof(mail_reply_ready) == MAIL_REPLY_READY_BYTES, "mail.reply_ready is 120 bytes");
_Static_assert(sizeof(mail_reply_sent) == MAIL_REPLY_SENT_BYTES, "mail.reply_sent is 64 bytes");
_Static_assert(sizeof(mail_reply_failed) == MAIL_REPLY_FAILED_BYTES, "mail.reply_failed is 32 bytes");
_Static_assert(sizeof(mail_reply_unknown) == MAIL_REPLY_UNKNOWN_BYTES, "mail.reply_unknown is 32 bytes");
_Static_assert(sizeof(mail_reply_resolved) == MAIL_REPLY_RESOLVED_BYTES, "mail.reply_resolved is 64 bytes");
_Static_assert(sizeof(mail_reply_withdrawn) == MAIL_REPLY_WITHDRAWN_BYTES, "mail.reply_withdrawn is 32 bytes");
_Static_assert(sizeof(mail_reply_rejected) == MAIL_REPLY_REJECTED_BYTES, "mail.reply_rejected is 32 bytes");
_Static_assert(sizeof(mail_receive_window) == MAIL_RECEIVE_WINDOW_BYTES, "mail.receive_window is 48 bytes");

extern const ev_entry mail_receive_message_entry;
extern const ev_entry mail_mark_seen_entry;
extern const ev_entry mail_mark_answered_entry;
extern const ev_entry mail_mark_dropped_entry;
extern const ev_entry mail_set_retention_entry;
extern const ev_entry mail_thread_opened_entry;
extern const ev_entry mail_message_received_entry;
extern const ev_entry mail_message_seen_entry;
extern const ev_entry mail_message_answered_entry;
extern const ev_entry mail_message_dropped_entry;
extern const ev_entry mail_message_removed_entry;
extern const ev_entry mail_retention_set_entry;
extern const ev_entry mail_rejected_entry;
extern const ev_entry mail_reply_draft_entry;
extern const ev_entry mail_reply_edit_entry;
extern const ev_entry mail_reply_rewrite_entry;
extern const ev_entry mail_reply_approve_entry;
extern const ev_entry mail_reply_withdraw_entry;
extern const ev_entry mail_reply_resolve_unknown_entry;
extern const ev_entry mail_set_answer_window_entry;
extern const ev_entry mail_reply_drafted_entry;
extern const ev_entry mail_reply_edited_entry;
extern const ev_entry mail_reply_rewritten_entry;
extern const ev_entry mail_reply_approved_entry;
extern const ev_entry mail_reply_ready_entry;
extern const ev_entry mail_reply_sent_entry;
extern const ev_entry mail_reply_failed_entry;
extern const ev_entry mail_reply_unknown_entry;
extern const ev_entry mail_reply_resolved_entry;
extern const ev_entry mail_reply_withdrawn_entry;
extern const ev_entry mail_answer_window_set_entry;
extern const ev_entry mail_reply_rejected_entry;
extern const ev_entry mail_receive_window_entry;
extern const ev_catalog mail_catalog;

#endif
