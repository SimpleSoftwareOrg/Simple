#ifndef SYSTEMS_INBOX_SOURCES_SUBMIT_ASK_SUBMIT_ASK_H
#define SYSTEMS_INBOX_SOURCES_SUBMIT_ASK_SUBMIT_ASK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"

enum {
    SUBMIT_ASK_ARENA_BYTES = 262144,
    SUBMIT_ASK_TEXT_BYTES = 4096,
    SUBMIT_ASK_TOOL_SUBMIT = 0,
    SUBMIT_ASK_TOOL_KNOWN = 1,
    SUBMIT_ASK_TOOLS = SOURCES_SUBMIT_ASK_TOOLS,
    SUBMIT_ASK_REASON_BUCKETS = 16,
    SUBMIT_ASK_SITES_MAX = SOURCES_SUBMIT_SITES_MAX,
    SUBMIT_ASK_WORKERS_MAX = SOURCES_SUBMIT_WORKERS_MAX,
    SUBMIT_ASK_DEDUP_CAP = SOURCES_SUBMIT_DEDUP_CAP,
    SUBMIT_ASK_KNOWN_MAX = SOURCES_SUBMIT_KNOWN_MAX,
    SUBMIT_ASK_RATE_DEFAULT = SOURCES_SUBMIT_RATE_DEFAULT,
    SUBMIT_ASK_RATE_MAX = SOURCES_SUBMIT_RATE_MAX,
    SUBMIT_ASK_RATE_WINDOW_S = SOURCES_SUBMIT_RATE_WINDOW_S,
    SUBMIT_ASK_TEXT_BYTES_MAX = SOURCES_SUBMIT_TEXT_BYTES_MAX
};

typedef struct submit_ask_site_slot {
    uint8_t name[SOURCES_SUBMIT_SITE_NAME_MAX];
    uint8_t name_bytes;
    uint8_t used;
    uint8_t reserved[6];
} submit_ask_site_slot;

typedef struct submit_ask_rate_slot {
    uint8_t worker_hash[SOURCES_HASH_BYTES];
    int64_t times[SOURCES_SUBMIT_RATE_MAX];
    uint32_t next;
    uint32_t count;
} submit_ask_rate_slot;

typedef struct submit_ask_book {
    submit_ask_site_slot sites[SOURCES_SUBMIT_SITES_MAX];
    uint8_t workers[SOURCES_SUBMIT_WORKERS_MAX][SOURCES_HASH_BYTES];
    submit_ask_rate_slot rates[SOURCES_SUBMIT_WORKERS_MAX];
    uint8_t dedup[SOURCES_SUBMIT_DEDUP_CAP][SOURCES_HASH_BYTES];
    uint32_t site_count;
    uint32_t worker_count;
    uint32_t dedup_count;
    uint32_t dedup_next;
    uint32_t rate_per_hour;
    uint32_t max_text_bytes;
    uint32_t accepted_count;
    uint32_t refused_count;
    uint32_t refused_by_reason[SUBMIT_ASK_REASON_BUCKETS];
} submit_ask_book;

typedef struct submit_ask_state {
    submit_ask_book book;
} submit_ask_state;

typedef struct submit_ask_scratch {
    _Alignas(16) unsigned char arena[SUBMIT_ASK_ARENA_BYTES];
    char text[SUBMIT_ASK_TEXT_BYTES];
} submit_ask_scratch;

_Static_assert(sizeof(submit_ask_site_slot) == 40, "submit_ask_site_slot is 40 bytes");
_Static_assert(sizeof(submit_ask_rate_slot) == 2088, "submit_ask_rate_slot is 2088 bytes");
_Static_assert(sizeof(submit_ask_book) == 41984, "submit_ask_book is 41984 bytes");
_Static_assert(sizeof(submit_ask_state) == 41984, "submit_ask_state is 41984 bytes");
_Static_assert(sizeof(submit_ask_scratch) == 266240, "submit_ask_scratch is 266240 bytes");

extern const ev_module submit_ask_module;

__attribute__((warn_unused_result)) bool submit_ask_worker_hash(uint32_t person, uint8_t out_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) bool submit_ask_dedup_hash(core_str_t site, const uint8_t ext_id_hash[SOURCES_HASH_BYTES],
                                                               uint8_t out_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) const char *submit_ask_reason_text(uint8_t reason);
__attribute__((warn_unused_result)) uint32_t submit_ask_rate_limit(const submit_ask_book *book);
__attribute__((warn_unused_result)) uint32_t submit_ask_max_text_bytes(const submit_ask_book *book);
__attribute__((warn_unused_result)) uint32_t submit_ask_site_count(const submit_ask_book *book);
__attribute__((warn_unused_result)) bool submit_ask_site_allowed(const submit_ask_book *book, core_str_t site);
__attribute__((warn_unused_result)) uint32_t submit_ask_worker_count(const submit_ask_book *book);
__attribute__((warn_unused_result)) bool submit_ask_worker_allowed(const submit_ask_book *book, const uint8_t worker_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) uint32_t submit_ask_dedup_count(const submit_ask_book *book);
__attribute__((warn_unused_result)) bool submit_ask_dedup_seen(const submit_ask_book *book, const uint8_t dedup_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) uint32_t submit_ask_accepted_count(const submit_ask_book *book);
__attribute__((warn_unused_result)) uint32_t submit_ask_refused_count(const submit_ask_book *book);
__attribute__((warn_unused_result)) uint32_t submit_ask_refused_reason_count(const submit_ask_book *book, uint8_t reason);
__attribute__((warn_unused_result)) uint32_t submit_ask_rate_used(const submit_ask_book *book, const uint8_t worker_hash[SOURCES_HASH_BYTES],
                                                                  int64_t now_utc);

#endif
