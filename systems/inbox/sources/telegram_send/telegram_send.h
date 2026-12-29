#ifndef SYSTEMS_INBOX_SOURCES_TELEGRAM_SEND_TELEGRAM_SEND_H
#define SYSTEMS_INBOX_SOURCES_TELEGRAM_SEND_TELEGRAM_SEND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"

enum {
    TELEGRAM_SEND_QUEUE_CAP = 16,
    TELEGRAM_SEND_SCRATCH_BYTES = 16384,
    TELEGRAM_SEND_JSON_SCRATCH = 1024,
    TELEGRAM_SEND_MAX_ATTEMPTS = SOURCES_TELEGRAM_SEND_MAX_ATTEMPTS,
    TELEGRAM_SEND_TEXT_MAX_BYTES = SOURCES_TELEGRAM_SEND_TEXT_MAX_BYTES,
    TELEGRAM_SEND_CHAT_MAX_BYTES = SOURCES_TELEGRAM_SEND_CHAT_MAX_BYTES,
    TELEGRAM_SEND_RETRY_MAX_S = OUTCALL_RETRY_AFTER_MAX,
    TELEGRAM_SEND_BUDGET_MS = OUTCALL_BUDGET_MAX_MS
};

enum {
    TELEGRAM_SEND_DRIVER_ANSWERED = 0,
    TELEGRAM_SEND_DRIVER_UNREACHABLE = 1,
    TELEGRAM_SEND_DRIVER_TLS = 2,
    TELEGRAM_SEND_DRIVER_TIMEOUT = 3,
    TELEGRAM_SEND_DRIVER_TOO_LARGE = 4,
    TELEGRAM_SEND_DRIVER_BAD_ANSWER = 5,
    TELEGRAM_SEND_DRIVER_NO_SECRET = 6,
    TELEGRAM_SEND_DRIVER_BUSY = 7,
    TELEGRAM_SEND_DRIVER_NO_ROOM = 8,
    TELEGRAM_SEND_DRIVER_AGAIN = 9,
    TELEGRAM_SEND_DRIVER_BAD_BLOB = 10,
    TELEGRAM_SEND_DRIVER_KEY_LOCKED = 12,
    TELEGRAM_SEND_DRIVER_KEY_AWAY = 13
};

enum {
    TELEGRAM_SEND_SLOT_EMPTY = 0,
    TELEGRAM_SEND_SLOT_QUEUED = 1,
    TELEGRAM_SEND_SLOT_WANTED = 2,
    TELEGRAM_SEND_SLOT_IN_FLIGHT = 3,
    TELEGRAM_SEND_SLOT_RETRY_WAIT = 4,
    TELEGRAM_SEND_SLOT_CANCELLED = 5
};

typedef struct telegram_send_arg {
    uint64_t send_seq;
    uint8_t reply_id[16];
    uint8_t reserved[32];
} telegram_send_arg;

typedef struct telegram_send_done_arg {
    uint8_t far_id_hash[SOURCES_HASH_BYTES];
    uint8_t fail_reason;
    uint8_t unk_reason;
    uint8_t has_far_id;
    uint8_t reserved[13];
} telegram_send_done_arg;

typedef struct telegram_send_item {
    uint64_t send_seq;
    uint64_t go_seq;
    uint64_t go_starts;
    uint8_t reply_id[16];
    uint8_t recipient_blob_hash[SOURCES_HASH_BYTES];
    uint8_t text_hash[SOURCES_HASH_BYTES];
    uint32_t text_bytes;
    uint32_t recipient_blob_bytes;
    uint32_t call;
    uint32_t left_s;
    uint8_t attempts;
    uint8_t state;
    uint8_t cancel_reason;
    uint8_t has_go;
    uint8_t reserved[4];
} telegram_send_item;

typedef struct telegram_send_book {
    telegram_send_item items[TELEGRAM_SEND_QUEUE_CAP];
    uint32_t last_call;
    uint32_t last_tick_s;
    uint32_t wake_s;
    uint32_t active_count;
    uint32_t sent_count;
    uint32_t failed_count;
    uint32_t unknown_count;
    uint32_t cancelled_count;
    uint8_t tick_seen;
    uint8_t reserved[7];
} telegram_send_book;

typedef struct telegram_send_state {
    telegram_send_book book;
} telegram_send_state;

_Static_assert(sizeof(telegram_send_arg) == OUTCALL_ARG_BYTES, "telegram_send_arg is 56 bytes");
_Static_assert(sizeof(telegram_send_done_arg) == OUTCALL_DONE_ARG_BYTES,
               "telegram_send_done_arg is 48 bytes");
_Static_assert(sizeof(telegram_send_item) == 128, "telegram_send_item is 128 bytes");
_Static_assert(sizeof(telegram_send_book) == 2088, "telegram_send_book is 2088 bytes");
_Static_assert(sizeof(telegram_send_state) == 2088, "telegram_send_state is 2088 bytes");

extern const ev_module telegram_send_module;

__attribute__((warn_unused_result)) bool telegram_send_far_id_hash(int64_t message_id, uint8_t out_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) const telegram_send_item *telegram_send_find_reply(const telegram_send_book *book,
                                                                                       const uint8_t reply_id[16]);
__attribute__((warn_unused_result)) bool telegram_send_busy(const telegram_send_book *book);
__attribute__((warn_unused_result)) uint32_t telegram_send_pending_count(const telegram_send_book *book);

#endif
