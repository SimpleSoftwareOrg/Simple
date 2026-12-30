#ifndef SYSTEMS_INBOX_SOURCES_REVIEWS_SEND_REVIEWS_SEND_H
#define SYSTEMS_INBOX_SOURCES_REVIEWS_SEND_REVIEWS_SEND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"

enum {
    REVIEWS_SEND_QUEUE_CAP = 16,
    REVIEWS_SEND_SCRATCH_BYTES = 16384,
    REVIEWS_SEND_JSON_SCRATCH = 1024,
    REVIEWS_SEND_MAX_ATTEMPTS = SOURCES_REVIEWS_SEND_MAX_ATTEMPTS,
    REVIEWS_SEND_TEXT_MAX_BYTES = SOURCES_REVIEWS_SEND_TEXT_MAX_BYTES,
    REVIEWS_SEND_NAME_MAX_BYTES = SOURCES_RECIPIENT_BLOB_LONG_MAX_BYTES,
    REVIEWS_SEND_RETRY_MAX_S = OUTCALL_RETRY_AFTER_MAX,
    REVIEWS_SEND_BUDGET_MS = OUTCALL_BUDGET_MAX_MS
};

enum {
    REVIEWS_SEND_DRIVER_ANSWERED = 0,
    REVIEWS_SEND_DRIVER_UNREACHABLE = 1,
    REVIEWS_SEND_DRIVER_TLS = 2,
    REVIEWS_SEND_DRIVER_TIMEOUT = 3,
    REVIEWS_SEND_DRIVER_TOO_LARGE = 4,
    REVIEWS_SEND_DRIVER_BAD_ANSWER = 5,
    REVIEWS_SEND_DRIVER_NO_SECRET = 6,
    REVIEWS_SEND_DRIVER_BUSY = 7,
    REVIEWS_SEND_DRIVER_NO_ROOM = 8,
    REVIEWS_SEND_DRIVER_AGAIN = 9,
    REVIEWS_SEND_DRIVER_BAD_BLOB = 10
};

enum {
    REVIEWS_SEND_SLOT_EMPTY = 0,
    REVIEWS_SEND_SLOT_QUEUED = 1,
    REVIEWS_SEND_SLOT_WANTED = 2,
    REVIEWS_SEND_SLOT_IN_FLIGHT = 3,
    REVIEWS_SEND_SLOT_RETRY_WAIT = 4,
    REVIEWS_SEND_SLOT_CANCELLED = 5
};

enum {
    REVIEWS_SEND_TOKEN_UNASKED = 0,
    REVIEWS_SEND_TOKEN_ASKED = 1,
    REVIEWS_SEND_TOKEN_TAKEN = 2
};

typedef struct reviews_send_arg {
    uint64_t send_seq;
    uint8_t reply_id[16];
    uint8_t reserved[32];
} reviews_send_arg;

typedef struct reviews_send_done_arg {
    uint8_t far_id_hash[SOURCES_HASH_BYTES];
    uint8_t fail_reason;
    uint8_t unk_reason;
    uint8_t has_far_id;
    uint8_t reserved[13];
} reviews_send_done_arg;

typedef struct reviews_send_item {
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
    uint8_t token_step;
    uint8_t withdrawn;
    uint8_t reserved[2];
} reviews_send_item;

typedef struct reviews_send_book {
    reviews_send_item items[REVIEWS_SEND_QUEUE_CAP];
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
} reviews_send_book;

typedef struct reviews_send_state {
    reviews_send_book book;
} reviews_send_state;

_Static_assert(sizeof(reviews_send_arg) == OUTCALL_ARG_BYTES, "reviews_send_arg is 56 bytes");
_Static_assert(sizeof(reviews_send_done_arg) == OUTCALL_DONE_ARG_BYTES,
               "reviews_send_done_arg is 48 bytes");
_Static_assert(sizeof(reviews_send_item) == 128, "reviews_send_item is 128 bytes");
_Static_assert(sizeof(reviews_send_book) == 2088, "reviews_send_book is 2088 bytes");
_Static_assert(sizeof(reviews_send_state) == 2088, "reviews_send_state is 2088 bytes");

extern const ev_module reviews_send_module;

__attribute__((warn_unused_result)) const reviews_send_item *reviews_send_find_reply(const reviews_send_book *book,
                                                                                     const uint8_t reply_id[16]);
__attribute__((warn_unused_result)) bool reviews_send_busy(const reviews_send_book *book);
__attribute__((warn_unused_result)) uint32_t reviews_send_pending_count(const reviews_send_book *book);

#endif
