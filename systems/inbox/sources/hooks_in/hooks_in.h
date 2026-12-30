#ifndef SYSTEMS_INBOX_SOURCES_HOOKS_IN_HOOKS_IN_H
#define SYSTEMS_INBOX_SOURCES_HOOKS_IN_HOOKS_IN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/hooks/catalog/hooks_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"

enum {
    HOOKS_IN_SCRATCH_BYTES = 24576,
    HOOKS_IN_TEXT_SCRATCH = 256,
    HOOKS_IN_JSON_DEPTH = 16,
    HOOKS_IN_JSON_TOKENS_MAX = 8192,
    HOOKS_IN_ID_MAX_BYTES = 128,
    HOOKS_IN_ACCOUNTS_MAX = SOURCES_HOOK_ACCOUNTS_MAX,
    HOOKS_IN_DEDUP_CAP = SOURCES_HOOK_DEDUP_CAP,
    HOOKS_IN_ITEMS_MAX = SOURCES_HOOK_ITEMS_MAX,
    HOOKS_IN_DM_WINDOW_DEFAULT_S = SOURCES_HOOK_DM_WINDOW_DEFAULT_S,
    HOOKS_IN_COMMENT_WINDOW_DEFAULT_S = SOURCES_HOOK_COMMENT_WINDOW_DEFAULT_S
};

typedef struct hooks_in_account_slot {
    uint8_t account_hash[SOURCES_HASH_BYTES];
    uint8_t product;
    uint8_t used;
    uint8_t reserved[6];
} hooks_in_account_slot;

typedef struct hooks_in_counters {
    uint32_t bodies;
    uint32_t accepted;
    uint32_t no_text;
    uint32_t malformed;
    uint32_t wrong_account;
    uint32_t echo;
    uint32_t own_sender;
    uint32_t removed;
    uint32_t duplicate;
    uint32_t cut;
} hooks_in_counters;

typedef struct hooks_in_book {
    hooks_in_account_slot accounts[SOURCES_HOOK_ACCOUNTS_MAX];
    uint8_t dedup[SOURCES_HOOK_DEDUP_CAP][SOURCES_HASH_BYTES];
    hooks_in_counters counters;
    uint32_t account_count;
    uint32_t dedup_count;
    uint32_t dedup_next;
    uint32_t dm_window_s;
    uint32_t comment_window_s;
    uint32_t disabled;
} hooks_in_book;

typedef struct hooks_in_state {
    hooks_in_book book;
} hooks_in_state;

_Static_assert(sizeof(hooks_in_account_slot) == 40, "hooks_in_account_slot is 40 bytes");
_Static_assert(sizeof(hooks_in_counters) == 40, "hooks_in_counters is 40 bytes");
_Static_assert(sizeof(hooks_in_book) == 8576, "hooks_in_book is 8576 bytes");
_Static_assert(sizeof(hooks_in_state) == 8576, "hooks_in_state is 8576 bytes");

extern const ev_module hooks_in_module;

__attribute__((warn_unused_result)) bool hooks_in_account_hash(core_str_t account_id, uint8_t out_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) uint32_t hooks_in_dm_window_s(const hooks_in_book *book);
__attribute__((warn_unused_result)) uint32_t hooks_in_comment_window_s(const hooks_in_book *book);
__attribute__((warn_unused_result)) uint32_t hooks_in_account_count(const hooks_in_book *book);
__attribute__((warn_unused_result)) bool hooks_in_account_allowed(const hooks_in_book *book, uint8_t product,
                                                                  const uint8_t account_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) uint32_t hooks_in_dedup_count(const hooks_in_book *book);
__attribute__((warn_unused_result)) bool hooks_in_dedup_seen(const hooks_in_book *book, const uint8_t ext_id_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) hooks_in_counters hooks_in_counters_of(const hooks_in_book *book);

#endif
