#ifndef LIB_FMT_PASSKEYDATA_PASSKEYDATA_H
#define LIB_FMT_PASSKEYDATA_PASSKEYDATA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    PASSKEYDATA_ADDRESS_HASH_BYTES = 32,
    PASSKEYDATA_MODEL_BYTES = 16,
    PASSKEYDATA_ID_MAX_BYTES = 1023,
    PASSKEYDATA_COORDINATE_BYTES = 32,
    PASSKEYDATA_KEY_BYTES = 77,
    PASSKEYDATA_CLIENT_MAX_BYTES = 1024,
    PASSKEYDATA_SCRATCH_BYTES = 2 * PASSKEYDATA_CLIENT_MAX_BYTES
};

enum {
    PASSKEYDATA_PRESENT = 0x01,
    PASSKEYDATA_VERIFIED = 0x04,
    PASSKEYDATA_MAY_BACK_UP = 0x08,
    PASSKEYDATA_BACKED_UP = 0x10,
    PASSKEYDATA_NEW_KEY = 0x40,
    PASSKEYDATA_MORE = 0x80
};

typedef enum {
    PASSKEYDATA_OK = 0,
    PASSKEYDATA_E_ARG,
    PASSKEYDATA_E_SIZE,
    PASSKEYDATA_E_KEY_FORM,
    PASSKEYDATA_E_JSON,
    PASSKEYDATA_E_TWICE,
    PASSKEYDATA_E_MISSING,
    PASSKEYDATA_E_VALUE,
    PASSKEYDATA_E_BASE64
} passkeydata_code;

typedef struct passkeydata_device {
    const uint8_t *address_hash;
    const uint8_t *model;
    const uint8_t *id;
    const uint8_t *x;
    const uint8_t *y;
    uint32_t counter;
    uint16_t id_size;
    uint8_t flags;
} passkeydata_device;

typedef struct passkeydata_client {
    core_str_t type;
    core_str_t challenge;
    core_str_t origin;
    core_str_t top_origin;
    bool cross_origin;
} passkeydata_client;

__attribute__((warn_unused_result)) passkeydata_code passkeydata_device_read(const uint8_t *bytes, size_t size, passkeydata_device *device);

__attribute__((warn_unused_result)) passkeydata_code passkeydata_client_read(core_str_t text, void *scratch, size_t scratch_size,
                                                                             passkeydata_client *client);

#endif
