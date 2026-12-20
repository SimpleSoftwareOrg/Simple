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
    MAIL_CLOCK_TICK = MAIL_SCOPE * EV_SCOPE_KINDS + 13
};

enum {
    MAIL_ENTRIES = 14,
    MAIL_LIBRARIES = 1,
    MAIL_ID_BYTES = 16,
    MAIL_HASH_BYTES = 32,
    MAIL_CHANNELS_MAX = 16,
    MAIL_TEXT_BYTES_MAX = 1048576,
    MAIL_RETENTION_MIN_DAYS = 1,
    MAIL_RETENTION_MAX_DAYS = 365,
    MAIL_RETENTION_OPEN_DEFAULT_DAYS = 30,
    MAIL_RETENTION_CLOSED_DEFAULT_DAYS = 7,
    MAIL_SECONDS_PER_DAY = 86400
};

enum {
    MAIL_RECEIVE_MESSAGE_BYTES = 136,
    MAIL_MARK_STATE_BYTES = 24,
    MAIL_RETENTION_SET_BYTES = 8,
    MAIL_THREAD_OPENED_BYTES = 32,
    MAIL_MESSAGE_RECEIVED_BYTES = 112,
    MAIL_STATE_CHANGED_BYTES = 32,
    MAIL_MESSAGE_REMOVED_BYTES = 64,
    MAIL_REJECTED_BYTES = 24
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

_Static_assert(sizeof(mail_receive_message) == MAIL_RECEIVE_MESSAGE_BYTES, "mail.receive_message is 136 bytes");
_Static_assert(sizeof(mail_mark_state) == MAIL_MARK_STATE_BYTES, "mail.mark_state is 24 bytes");
_Static_assert(sizeof(mail_retention_set) == MAIL_RETENTION_SET_BYTES, "mail.retention_set is 8 bytes");
_Static_assert(sizeof(mail_thread_opened) == MAIL_THREAD_OPENED_BYTES, "mail.thread_opened is 32 bytes");
_Static_assert(sizeof(mail_message_received) == MAIL_MESSAGE_RECEIVED_BYTES, "mail.message_received is 112 bytes");
_Static_assert(sizeof(mail_state_changed) == MAIL_STATE_CHANGED_BYTES, "mail.state_changed is 32 bytes");
_Static_assert(sizeof(mail_message_removed) == MAIL_MESSAGE_REMOVED_BYTES, "mail.message_removed is 64 bytes");
_Static_assert(sizeof(mail_rejected) == MAIL_REJECTED_BYTES, "mail.rejected is 24 bytes");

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
extern const ev_catalog mail_catalog;

#endif
