#ifndef SYSTEMS_DESK_GUEST_CATALOG_GUEST_BLOB_H
#define SYSTEMS_DESK_GUEST_CATALOG_GUEST_BLOB_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    GUEST_BLOB_SCOPE = 1,
    GUEST_INPUT_BLOB_TYPE_WANTED = GUEST_BLOB_SCOPE * EV_SCOPE_KINDS + 39,
    GUEST_INPUT_BLOB_KEY = GUEST_BLOB_SCOPE * EV_SCOPE_KINDS + 40,
    GUEST_DRIVER_BLOB_KEY = GUEST_BLOB_SCOPE * EV_SCOPE_KINDS + 41
};

enum {
    GUEST_BLOB_TEXT_MAX = 8192,
    GUEST_BLOB_TYPE_WANTED_BYTES = 48,
    GUEST_BLOB_KEY_BYTES = 56
};

typedef struct guest_input_blob_type_wanted {
    uint8_t blob_hash[EV_BLOB_HASH_BYTES];
    uint32_t offset;
    uint32_t length;
    uint32_t key_events;
    uint16_t site_id;
    uint8_t field_code;
    uint8_t reserved;
} guest_input_blob_type_wanted;

typedef struct guest_input_blob_key {
    uint64_t request_id;
    uint8_t blob_hash[EV_BLOB_HASH_BYTES];
    uint32_t offset;
    uint32_t length;
    uint32_t key_index;
    uint32_t delay_us;
} guest_input_blob_key;

extern const ev_entry guest_input_blob_type_wanted_entry;
extern const ev_entry guest_input_blob_key_entry;
extern const ev_entry guest_driver_blob_key_entry;

#endif
