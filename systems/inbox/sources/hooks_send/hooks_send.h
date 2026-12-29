#ifndef SYSTEMS_INBOX_SOURCES_HOOKS_SEND_HOOKS_SEND_H
#define SYSTEMS_INBOX_SOURCES_HOOKS_SEND_HOOKS_SEND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"

enum {
    HOOKS_SEND_QUEUE_CAP = 16,
    HOOKS_SEND_SCRATCH_BYTES = 16384,
    HOOKS_SEND_JSON_SCRATCH = 1024,
    HOOKS_SEND_MAX_ATTEMPTS = 3,
    HOOKS_SEND_TEXT_MAX_BYTES = SOURCES_PAGE_SEND_TEXT_MAX_BYTES,
    HOOKS_SEND_RECIPIENT_MAX_BYTES = SOURCES_RECIPIENT_BLOB_LONG_MAX_BYTES,
    HOOKS_SEND_RETRY_MAX_S = OUTCALL_RETRY_AFTER_MAX,
    HOOKS_SEND_BUDGET_MS = OUTCALL_BUDGET_MAX_MS,
    HOOKS_SEND_ID_MAX_BYTES = SOURCES_RECIPIENT_BLOB_LONG_MAX_BYTES
};

enum {
    HOOKS_SEND_DRIVER_ANSWERED = 0,
    HOOKS_SEND_DRIVER_UNREACHABLE = 1,
    HOOKS_SEND_DRIVER_TLS = 2,
    HOOKS_SEND_DRIVER_TIMEOUT = 3,
    HOOKS_SEND_DRIVER_TOO_LARGE = 4,
    HOOKS_SEND_DRIVER_BAD_ANSWER = 5,
    HOOKS_SEND_DRIVER_NO_SECRET = 6,
    HOOKS_SEND_DRIVER_BUSY = 7,
    HOOKS_SEND_DRIVER_NO_ROOM = 8,
    HOOKS_SEND_DRIVER_AGAIN = 9,
    HOOKS_SEND_DRIVER_BAD_BLOB = 10
};

enum {
    HOOKS_SEND_SLOT_EMPTY = 0,
    HOOKS_SEND_SLOT_QUEUED = 1,
    HOOKS_SEND_SLOT_WANTED = 2,
    HOOKS_SEND_SLOT_IN_FLIGHT = 3,
    HOOKS_SEND_SLOT_RETRY_WAIT = 4,
    HOOKS_SEND_SLOT_CANCELLED = 5
};

typedef struct hooks_send_arg {
    uint64_t send_seq;
    uint8_t reply_id[16];
    uint8_t reserved[32];
} hooks_send_arg;

typedef struct hooks_send_done_arg {
    uint8_t far_id_hash[SOURCES_HASH_BYTES];
    uint8_t fail_reason;
    uint8_t unk_reason;
    uint8_t has_far_id;
    uint8_t reserved[13];
} hooks_send_done_arg;

typedef struct hooks_send_item {
    uint64_t send_seq;
    uint64_t go_seq;
    uint64_t go_starts;
    int64_t window_closes_utc;
    uint8_t reply_id[16];
    uint8_t recipient_blob_hash[SOURCES_HASH_BYTES];
    uint8_t text_hash[SOURCES_HASH_BYTES];
    uint32_t text_bytes;
    uint32_t recipient_blob_bytes;
    uint32_t call;
    uint32_t left_s;
    uint16_t operation;
    uint8_t attempts;
    uint8_t state;
    uint8_t cancel_reason;
    uint8_t has_go;
    uint8_t reserved[2];
} hooks_send_item;

typedef struct hooks_send_book {
    hooks_send_item items[HOOKS_SEND_QUEUE_CAP];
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
} hooks_send_book;

typedef struct hooks_send_state {
    hooks_send_book book;
} hooks_send_state;

_Static_assert(sizeof(hooks_send_arg) == OUTCALL_ARG_BYTES, "hooks_send_arg is 56 bytes");
_Static_assert(sizeof(hooks_send_done_arg) == OUTCALL_DONE_ARG_BYTES,
               "hooks_send_done_arg is 48 bytes");
_Static_assert(sizeof(hooks_send_item) == 136, "hooks_send_item is 136 bytes");
_Static_assert(sizeof(hooks_send_book) == 2216, "hooks_send_book is 2216 bytes");
_Static_assert(sizeof(hooks_send_state) == 2216, "hooks_send_state is 2216 bytes");

extern const ev_module hooks_send_module;

__attribute__((warn_unused_result)) bool hooks_send_far_id_hash(core_str_t reply_id, uint8_t out_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) const hooks_send_item *hooks_send_find_reply(const hooks_send_book *book,
                                                                                 const uint8_t reply_id[16]);
__attribute__((warn_unused_result)) bool hooks_send_busy(const hooks_send_book *book);
__attribute__((warn_unused_result)) uint32_t hooks_send_pending_count(const hooks_send_book *book);

#endif
