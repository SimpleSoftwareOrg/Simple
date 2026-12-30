#ifndef SYSTEMS_POSTING_CHANNELS_CATALOG_CHANNELS_KEYS_H
#define SYSTEMS_POSTING_CHANNELS_CATALOG_CHANNELS_KEYS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    CHANNELS_KEYS_MAX = 32,
    CHANNELS_KEY_FINGERPRINT_BYTES = 8,
    CHANNELS_KEY_PAGE_MAX = 256,
    CHANNELS_KEY_CHANGED_BYTES = 32,
    CHANNELS_KEY_PAGE_BYTES = 8
};

enum {
    CHANNELS_KEY_SET = 1,
    CHANNELS_KEY_BACK = 2,
    CHANNELS_KEY_REMOVED = 3,
    CHANNELS_KEY_RENEWED = 4,
    CHANNELS_KEY_FOUND_AT_START = 5,
    CHANNELS_KEY_MISSING_AT_START = 6,
    CHANNELS_KEY_ACTION_MAX = 6
};

typedef struct channels_key_changed {
    int64_t at_utc;
    uint32_t change;
    uint32_t person;
    uint8_t fingerprint[CHANNELS_KEY_FINGERPRINT_BYTES];
    uint8_t key;
    uint8_t action;
    uint8_t is_set;
    uint8_t has_previous;
    uint8_t reserved[4];
} channels_key_changed;

typedef struct channels_key_page {
    uint16_t address_bytes;
    uint8_t reserved[6];
} channels_key_page;

_Static_assert(sizeof(channels_key_changed) == CHANNELS_KEY_CHANGED_BYTES, "a key changed event is 32 bytes");
_Static_assert(sizeof(channels_key_page) == CHANNELS_KEY_PAGE_BYTES, "a key page event is 8 bytes");

extern const ev_entry channels_key_changed_entry;
extern const ev_entry channels_key_page_entry;

__attribute__((warn_unused_result)) bool channels_key_changed_valid(const channels_key_changed *event);
__attribute__((warn_unused_result)) bool channels_key_page_valid(const void *address, size_t len);

#endif
