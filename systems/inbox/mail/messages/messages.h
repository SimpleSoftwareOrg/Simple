#ifndef SYSTEMS_INBOX_MAIL_MESSAGES_MESSAGES_H
#define SYSTEMS_INBOX_MAIL_MESSAGES_MESSAGES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"

enum {
    MAIL_MESSAGES_CAP = 1024,
    MAIL_THREADS_CAP = 256,
    MAIL_SWEEP_MAX = 32,
    MAIL_REMOVED_HASHES_CAP = 1024,
    MAIL_FATE_UNKNOWN = 0,
    MAIL_FATE_PRESENT = 1,
    MAIL_FATE_REMOVED = 2
};

typedef struct mail_message_slot {
    uint8_t message_id[MAIL_ID_BYTES];
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t text_hash[MAIL_HASH_BYTES];
    uint8_t sender_hash[MAIL_HASH_BYTES];
    uint8_t ext_id_hash[MAIL_HASH_BYTES];
    int64_t received_utc;
    int64_t closed_utc;
    int64_t removed_utc;
    int64_t window_closes_utc;
    uint32_t text_bytes;
    uint32_t person;
    uint8_t channel;
    uint8_t state;
    uint8_t remove_reason;
    uint8_t reserved[5];
} mail_message_slot;

typedef struct mail_pending_ext {
    uint8_t ext_id_hash[MAIL_HASH_BYTES];
    uint8_t message_id[MAIL_ID_BYTES];
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t channel;
    uint8_t used;
    uint8_t reserved[6];
} mail_pending_ext;

typedef struct mail_thread_slot {
    uint8_t thread_id[MAIL_ID_BYTES];
    int64_t opened_utc;
    int64_t last_utc;
    uint32_t person_id;
    uint8_t channel;
    uint8_t used;
    uint8_t reserved[2];
} mail_thread_slot;

typedef struct mail_retention_slot {
    uint16_t open_days;
    uint16_t closed_days;
    uint8_t configured;
    uint8_t reserved[3];
} mail_retention_slot;

typedef struct mail_messages_book {
    mail_message_slot messages[MAIL_MESSAGES_CAP];
    mail_thread_slot threads[MAIL_THREADS_CAP];
    mail_retention_slot retention[MAIL_CHANNELS_MAX];
    uint8_t removed_hashes[MAIL_REMOVED_HASHES_CAP][MAIL_HASH_BYTES];
    mail_pending_ext pending_ext;
    uint32_t message_count;
    uint32_t thread_count;
    uint32_t rejected_count;
    uint32_t evicted_count;
    uint32_t removed_count;
    uint32_t removed_next;
} mail_messages_book;

typedef struct messages_state {
    mail_messages_book book;
} messages_state;

typedef struct mail_waiting_counts {
    uint32_t new_count;
    uint32_t seen_count;
    uint32_t total;
} mail_waiting_counts;

typedef struct mail_removal_item {
    uint8_t message_id[MAIL_ID_BYTES];
    uint8_t text_hash[MAIL_HASH_BYTES];
    int64_t deadline_utc;
    uint8_t channel;
    uint8_t reason;
    uint8_t reserved[6];
} mail_removal_item;

_Static_assert(sizeof(mail_message_slot) == 176, "mail_message_slot is 176 bytes");
_Static_assert(sizeof(mail_pending_ext) == 72, "mail_pending_ext is 72 bytes");
_Static_assert(sizeof(mail_thread_slot) == 40, "mail_thread_slot is 40 bytes");
_Static_assert(sizeof(mail_retention_slot) == 8, "mail_retention_slot is 8 bytes");
_Static_assert(sizeof(mail_messages_book) == 223456, "mail_messages_book is 223456 bytes");
_Static_assert(sizeof(mail_removal_item) == 64, "mail_removal_item is 64 bytes");

extern const ev_module messages_module;

__attribute__((warn_unused_result)) bool mail_messages_derive_id(uint8_t channel, const uint8_t ext_hash[MAIL_HASH_BYTES],
                                                                 const uint8_t thread_hash[MAIL_HASH_BYTES], uint8_t out_id[MAIL_ID_BYTES]);
__attribute__((warn_unused_result)) bool mail_messages_derive_thread_id(uint8_t channel, const uint8_t thread_hash[MAIL_HASH_BYTES],
                                                                        uint8_t out_id[MAIL_ID_BYTES]);
__attribute__((warn_unused_result)) bool mail_messages_can_move(uint8_t from_state, uint8_t to_state);
__attribute__((warn_unused_result)) int64_t mail_messages_deadline(const mail_messages_book *book, const mail_message_slot *slot,
                                                                   uint8_t *out_reason);
__attribute__((warn_unused_result)) const mail_message_slot *mail_messages_find(const mail_messages_book *book,
                                                                                const uint8_t message_id[MAIL_ID_BYTES]);
__attribute__((warn_unused_result)) const mail_thread_slot *mail_messages_find_thread(const mail_messages_book *book,
                                                                                      const uint8_t thread_id[MAIL_ID_BYTES]);
__attribute__((warn_unused_result)) mail_waiting_counts mail_messages_waiting(const mail_messages_book *book, uint8_t channel);
__attribute__((warn_unused_result)) size_t mail_messages_thread(const mail_messages_book *book, const uint8_t thread_id[MAIL_ID_BYTES],
                                                                const mail_message_slot **out, size_t cap);
__attribute__((warn_unused_result)) size_t mail_messages_removal_queue(const mail_messages_book *book, int64_t now_utc,
                                                                       mail_removal_item *out, size_t cap);
__attribute__((warn_unused_result)) uint32_t mail_messages_blob_fate(const mail_messages_book *book, const uint8_t hash[MAIL_HASH_BYTES]);
__attribute__((warn_unused_result)) bool mail_messages_window_closes_utc(const mail_messages_book *book,
                                                                         const uint8_t message_id[MAIL_ID_BYTES],
                                                                         int64_t *out_closes_utc);
__attribute__((warn_unused_result)) uint32_t mail_messages_thread_person(const mail_messages_book *book,
                                                                         const uint8_t thread_id[MAIL_ID_BYTES]);

#endif
