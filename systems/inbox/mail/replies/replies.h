#ifndef SYSTEMS_INBOX_MAIL_REPLIES_REPLIES_H
#define SYSTEMS_INBOX_MAIL_REPLIES_REPLIES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"

enum {
    MAIL_REPLIES_CAP = 256,
    MAIL_REPLIES_THREADS_CAP = 256,
    MAIL_REPLIES_MARK_BATCH = 8,
    MAIL_REPLIES_WINDOW_DEFAULT_S = 0
};

typedef struct mail_reply_slot {
    uint8_t reply_id[MAIL_ID_BYTES];
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t recipient_mark_hash[MAIL_HASH_BYTES];
    uint8_t text_hash[MAIL_HASH_BYTES];
    uint8_t approved_hash[MAIL_HASH_BYTES];
    uint8_t far_id_hash[MAIL_HASH_BYTES];
    int64_t created_utc;
    int64_t changed_utc;
    int64_t approved_utc;
    int64_t closed_utc;
    uint32_t revision;
    uint32_t text_bytes;
    uint32_t author_person;
    uint32_t approved_by;
    uint32_t resolved_by;
    uint8_t channel;
    uint8_t author_kind;
    uint8_t disclosure;
    uint8_t state;
    uint8_t fail_reason;
    uint8_t unknown_reason;
    uint8_t resolved_by_person;
    uint8_t reserved[5];
} mail_reply_slot;

typedef struct mail_reply_inbound_ref {
    uint8_t message_id[MAIL_ID_BYTES];
    uint8_t ext_id_hash[MAIL_HASH_BYTES];
    int64_t received_utc;
    int64_t window_closes_utc;
} mail_reply_inbound_ref;

typedef struct mail_reply_thread_slot {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t recipient_mark_hash[MAIL_HASH_BYTES];
    uint8_t last_ext_id_hash[MAIL_HASH_BYTES];
    uint8_t last_inbound_id[MAIL_ID_BYTES];
    int64_t opened_utc;
    int64_t last_inbound_utc;
    int64_t record_closes_utc;
    mail_reply_inbound_ref recent[MAIL_REPLIES_MARK_BATCH];
    uint8_t channel;
    uint8_t used;
    uint8_t mark_set;
    uint8_t has_inbound;
    uint8_t recent_count;
    uint8_t has_record_close;
    uint8_t reserved[2];
} mail_reply_thread_slot;

typedef struct mail_reply_pending_ext {
    uint8_t ext_id_hash[MAIL_HASH_BYTES];
    uint8_t message_id[MAIL_ID_BYTES];
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t channel;
    uint8_t used;
    uint8_t reserved[6];
} mail_reply_pending_ext;

typedef struct mail_reply_window_slot {
    uint32_t window_s;
    uint8_t configured;
    uint8_t reserved[3];
} mail_reply_window_slot;

typedef struct mail_replies_book {
    mail_reply_slot replies[MAIL_REPLIES_CAP];
    mail_reply_thread_slot threads[MAIL_REPLIES_THREADS_CAP];
    mail_reply_window_slot windows[MAIL_CHANNELS_MAX];
    mail_reply_pending_ext pending_ext;
    uint32_t reply_count;
    uint32_t open_count;
    uint32_t thread_count;
    uint32_t rejected_count;
    uint32_t evicted_count;
    uint32_t reserved;
} mail_replies_book;

typedef struct replies_state {
    mail_replies_book book;
} replies_state;

_Static_assert(sizeof(mail_reply_slot) == 224, "mail_reply_slot is 224 bytes");
_Static_assert(sizeof(mail_reply_inbound_ref) == 64, "mail_reply_inbound_ref is 64 bytes");
_Static_assert(sizeof(mail_reply_thread_slot) == 640, "mail_reply_thread_slot is 640 bytes");
_Static_assert(sizeof(mail_reply_window_slot) == 8, "mail_reply_window_slot is 8 bytes");
_Static_assert(sizeof(mail_reply_pending_ext) == 72, "mail_reply_pending_ext is 72 bytes");
_Static_assert(sizeof(mail_replies_book) == 221408, "mail_replies_book is 221408 bytes");

extern const ev_module replies_module;

bool mail_replies_derive_id(const uint8_t thread_id[MAIL_ID_BYTES], const uint8_t nonce[MAIL_ID_BYTES],
                            uint8_t out_id[MAIL_ID_BYTES]);
bool mail_replies_can_move(uint8_t from_state, uint8_t to_state);
const char *mail_replies_reason_text(uint8_t reason);
uint32_t mail_replies_window_s(const mail_replies_book *book, uint8_t channel);
bool mail_replies_window_closes_utc(const mail_replies_book *book, const mail_reply_thread_slot *thread,
                                    int64_t *out_closes_utc);
const mail_reply_slot *mail_replies_find(const mail_replies_book *book, const uint8_t reply_id[MAIL_ID_BYTES]);
const mail_reply_thread_slot *mail_replies_find_thread(const mail_replies_book *book,
                                                       const uint8_t thread_id[MAIL_ID_BYTES]);
const mail_reply_slot *mail_replies_in_flight(const mail_replies_book *book,
                                              const uint8_t thread_id[MAIL_ID_BYTES]);
size_t mail_replies_waiting_approval(const mail_replies_book *book, const mail_reply_slot **out, size_t cap);
size_t mail_replies_for_thread(const mail_replies_book *book, const uint8_t thread_id[MAIL_ID_BYTES],
                               const mail_reply_slot **out, size_t cap);

#endif
