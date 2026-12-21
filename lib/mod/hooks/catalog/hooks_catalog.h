#ifndef LIB_MOD_HOOKS_CATALOG_HOOKS_CATALOG_H
#define LIB_MOD_HOOKS_CATALOG_HOOKS_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    HOOKS_RECEIVED_BYTES = 48
};

enum {
    HOOKS_RECEIVED_HASH_BYTES = 32,
    HOOKS_RECEIVED_BODY_BYTES_MAX = 1048576,
    HOOKS_RECEIVED_RESERVED_BYTES = 3
};

enum {
    HOOKS_RECEIVED_PRODUCT_PAGE = 1,
    HOOKS_RECEIVED_PRODUCT_INSTAGRAM = 2
};

typedef struct hooks_received {
    uint8_t blob_hash[HOOKS_RECEIVED_HASH_BYTES];
    int64_t arrived_utc;
    uint32_t byte_count;
    uint8_t product;
    uint8_t reserved[HOOKS_RECEIVED_RESERVED_BYTES];
} hooks_received;

_Static_assert(sizeof(hooks_received) == HOOKS_RECEIVED_BYTES, "hooks_received is 48 bytes");
_Static_assert(offsetof(hooks_received, blob_hash) == 0, "hooks_received.blob_hash is at 0");
_Static_assert(offsetof(hooks_received, arrived_utc) == 32, "hooks_received.arrived_utc is at 32");
_Static_assert(offsetof(hooks_received, byte_count) == 40, "hooks_received.byte_count is at 40");
_Static_assert(offsetof(hooks_received, product) == 44, "hooks_received.product is at 44");
_Static_assert(offsetof(hooks_received, reserved) == 45, "hooks_received.reserved is at 45");

extern const ev_entry hooks_received_entry;
extern const ev_catalog hooks_library;

#endif
