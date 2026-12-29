#ifndef SYSTEMS_POSTING_CHANNELS_CATALOG_CHANNELS_STORE_H
#define SYSTEMS_POSTING_CHANNELS_CATALOG_CHANNELS_STORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/channels/catalog/channels_keys.h"

enum { CHANNELS_STORE_SEEN = 2 * EV_SCOPE_KINDS + 39, CHANNELS_STORE_SEEN_BYTES = 176 };

enum {
    CHANNELS_STORE_NONE = 0,
    CHANNELS_STORE_OPEN = 1,
    CHANNELS_STORE_LOCKED = 2,
    CHANNELS_STORE_AWAY = 3,
    CHANNELS_STORE_REFUSES = 4,
    CHANNELS_STORE_STATE_MAX = 4
};

enum {
    CHANNELS_STORE_KEY_NOT_KNOWN = 0,
    CHANNELS_STORE_KEY_THERE = 1,
    CHANNELS_STORE_KEY_MISSING = 2,
    CHANNELS_STORE_KEY_UNUSABLE = 3,
    CHANNELS_STORE_KEY_REFUSED = 4,
    CHANNELS_STORE_KEY_MAX = 4
};

typedef struct channels_store_seen {
    int64_t at_utc;
    uint8_t state;
    uint8_t reserved[7];
    uint8_t held[CHANNELS_KEYS_MAX];
    uint32_t version[CHANNELS_KEYS_MAX];
} channels_store_seen;

_Static_assert(sizeof(channels_store_seen) == CHANNELS_STORE_SEEN_BYTES, "a store seen event is 176 bytes");

extern const ev_entry channels_store_seen_entry;

bool channels_store_seen_valid(const channels_store_seen *event);
uint32_t channels_store_lacking(uint32_t lacking, const channels_store_seen *event);
bool channels_store_key_came(uint32_t lacking, const channels_store_seen *event);

#endif
