#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_KEYS_CHAN_KEYS_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_KEYS_CHAN_KEYS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/channels/chan_setup/chan_setup.h"

enum {
    CHAN_KEYS_SETTING = 7,
    CHAN_KEYS_ARENA_BYTES = 16384,
    CHAN_KEYS_NOTE_BYTES = 256,
    CHAN_KEYS_REPLY_BYTES = 24576,
    CHAN_KEYS_ROW_BYTES = 40,
    CHAN_KEYS_STATE_BYTES = 1720
};

typedef struct chan_keys_row {
    int64_t at_utc;
    int64_t missing_utc;
    uint32_t change;
    uint32_t person;
    uint8_t fingerprint[CHANNELS_KEY_FINGERPRINT_BYTES];
    uint8_t action;
    uint8_t is_set;
    uint8_t has_previous;
    uint8_t missing;
    uint8_t reserved[4];
} chan_keys_row;

typedef struct chan_keys_state {
    chan_keys_row rows[CHANNELS_KEYS_MAX];
    char page[CHANNELS_KEY_PAGE_MAX];
    uint32_t page_bytes;
    uint32_t unapplied;
    channels_store_seen store;
} chan_keys_state;

typedef struct chan_keys_scratch {
    _Alignas(16) unsigned char arena[CHAN_KEYS_ARENA_BYTES];
    char note[CHAN_KEYS_NOTE_BYTES];
    char reply[CHAN_KEYS_REPLY_BYTES];
} chan_keys_scratch;

_Static_assert(sizeof(chan_keys_row) == CHAN_KEYS_ROW_BYTES, "chan_keys_row is 40 bytes");
_Static_assert(sizeof(chan_keys_state) == CHAN_KEYS_STATE_BYTES, "chan_keys_state is 1720 bytes");

extern const ev_module chan_keys_module;

__attribute__((warn_unused_result)) const chan_keys_row *chan_keys_row_of(const chan_keys_state *state, uint32_t number);
__attribute__((warn_unused_result)) uint32_t chan_keys_change_of(const chan_keys_state *state, uint32_t number);
__attribute__((warn_unused_result)) core_str_t chan_keys_page_of(const chan_keys_state *state);
__attribute__((warn_unused_result)) uint8_t chan_keys_store_of(const chan_keys_state *state);
__attribute__((warn_unused_result)) uint8_t chan_keys_held_of(const chan_keys_state *state, uint32_t number);
__attribute__((warn_unused_result)) uint32_t chan_keys_unapplied_count(const chan_keys_state *state);
__attribute__((warn_unused_result)) uint32_t chan_keys_owner_of(const chan_setup_state *owners, core_str_t email);

#endif
