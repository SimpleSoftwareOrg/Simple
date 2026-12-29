#ifndef SYSTEMS_INBOX_SOURCES_TELEGRAM_IN_TELEGRAM_IN_H
#define SYSTEMS_INBOX_SOURCES_TELEGRAM_IN_TELEGRAM_IN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"

enum {
    TELEGRAM_IN_SCRATCH_BYTES = 49152,
    TELEGRAM_IN_TEXT_SCRATCH = 16384,
    TELEGRAM_IN_REQUEST_BUDGET_MS = OUTCALL_BUDGET_MAX_MS,
    TELEGRAM_IN_RETRY_FALLBACK_S = 30,
    TELEGRAM_IN_HTTP_OK = 200,
    TELEGRAM_IN_HTTP_UNAUTHORIZED = 401,
    TELEGRAM_IN_HTTP_CONFLICT = 409,
    TELEGRAM_IN_HTTP_LIMITED = 429
};

enum {
    TELEGRAM_IN_DRIVER_ANSWERED = 0,
    TELEGRAM_IN_DRIVER_UNREACHABLE = 1,
    TELEGRAM_IN_DRIVER_TLS = 2,
    TELEGRAM_IN_DRIVER_TIMEOUT = 3,
    TELEGRAM_IN_DRIVER_TOO_LARGE = 4,
    TELEGRAM_IN_DRIVER_BAD_ANSWER = 5,
    TELEGRAM_IN_DRIVER_NO_SECRET = 6,
    TELEGRAM_IN_DRIVER_BUSY = 7,
    TELEGRAM_IN_DRIVER_NO_ROOM = 8,
    TELEGRAM_IN_DRIVER_AGAIN = 9
};

typedef struct telegram_in_arg {
    int64_t offset;
    uint8_t limit;
    uint8_t timeout_s;
    uint8_t reserved[46];
} telegram_in_arg;

typedef struct telegram_in_done_arg {
    int64_t next_offset;
    uint16_t updates;
    uint16_t accepted;
    uint16_t dropped;
    uint16_t no_text;
    uint8_t stopped_reason;
    uint8_t reserved[31];
} telegram_in_done_arg;

typedef struct telegram_in_counts {
    uint16_t updates;
    uint16_t accepted;
    uint16_t dropped;
    uint16_t no_text;
} telegram_in_counts;

typedef struct telegram_in_poll {
    uint8_t allow[SOURCES_ALLOW_CAP][SOURCES_HASH_BYTES];
    int64_t next_offset;
    uint64_t go_seq;
    uint32_t allow_count;
    uint32_t period_s;
    uint32_t left_s;
    uint32_t last_tick_s;
    uint32_t call;
    uint32_t wake_s;
    uint16_t timeout_s;
    uint16_t last_updates;
    uint16_t last_accepted;
    uint16_t last_dropped;
    uint16_t last_no_text;
    uint8_t limit;
    uint8_t in_flight;
    uint8_t stopped_reason;
    uint8_t tick_seen;
    uint8_t go_active;
    uint8_t disabled;
} telegram_in_poll;

typedef struct telegram_in_state {
    telegram_in_poll poll;
} telegram_in_state;

_Static_assert(sizeof(telegram_in_arg) == OUTCALL_ARG_BYTES, "telegram_in_arg is 56 bytes");
_Static_assert(sizeof(telegram_in_done_arg) == OUTCALL_DONE_ARG_BYTES, "telegram_in_done_arg is 48 bytes");
_Static_assert(sizeof(telegram_in_poll) == 2104, "telegram_in_poll is 2104 bytes");
_Static_assert(sizeof(telegram_in_state) == 2104, "telegram_in_state is 2104 bytes");

extern const ev_module telegram_in_module;

__attribute__((warn_unused_result)) bool telegram_in_chat_hash(int64_t chat_id, uint8_t out_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) bool telegram_in_chat_blob_hash(int64_t chat_id, uint8_t out_hash[SOURCES_HASH_BYTES], uint32_t *out_bytes);
__attribute__((warn_unused_result)) int64_t telegram_in_offset(const telegram_in_poll *poll);
__attribute__((warn_unused_result)) uint32_t telegram_in_allow_count(const telegram_in_poll *poll);
__attribute__((warn_unused_result)) bool telegram_in_chat_allowed(const telegram_in_poll *poll, const uint8_t chat_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) telegram_in_counts telegram_in_last_counts(const telegram_in_poll *poll);
__attribute__((warn_unused_result)) bool telegram_in_stopped(const telegram_in_poll *poll, uint8_t *out_reason);
__attribute__((warn_unused_result)) bool telegram_in_in_flight(const telegram_in_poll *poll);
__attribute__((warn_unused_result)) bool telegram_in_poll_settings(const telegram_in_poll *poll, sources_settings_set *out_settings);

#endif
