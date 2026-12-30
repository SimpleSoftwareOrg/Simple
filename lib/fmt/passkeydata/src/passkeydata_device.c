#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/fmt/passkeydata/passkeydata.h"

enum { FLAGS_BYTES = 1, COUNTER_BYTES = 4, ID_SIZE_BYTES = 2 };

typedef struct reader {
    const uint8_t *at;
    size_t left;
} reader;

static const uint8_t key_head[] = {0xa5, 0x01, 0x02, 0x03, 0x26, 0x20, 0x01, 0x21, 0x58, 0x20};
static const uint8_t key_middle[] = {0x22, 0x58, 0x20};

_Static_assert(sizeof key_head + sizeof key_middle + 2 * PASSKEYDATA_COORDINATE_BYTES == PASSKEYDATA_KEY_BYTES,
               "the one form of an ES256 key is 77 bytes");

static const uint8_t *take(reader *rest, size_t size) {
    const uint8_t *taken = rest->at;
    if (rest->left < size) {
        return NULL;
    }
    rest->at += size;
    rest->left -= size;
    return taken;
}

static uint32_t number(const uint8_t *bytes, size_t size) {
    uint32_t value = 0;
    for (size_t at = 0; at < size; at++) {
        value = value << CORE_BITS_OF_BYTE | bytes[at];
    }
    return value;
}

static passkeydata_code take_fixed(reader *rest, const uint8_t *wanted, size_t size) {
    size_t there = rest->left < size ? rest->left : size;
    if (memcmp(rest->at, wanted, there) != 0) {
        return PASSKEYDATA_E_KEY_FORM;
    }
    return take(rest, size) == NULL ? PASSKEYDATA_E_SIZE : PASSKEYDATA_OK;
}

static passkeydata_code read_key(reader *rest, passkeydata_device *device) {
    passkeydata_code code = take_fixed(rest, key_head, sizeof key_head);
    if (code != PASSKEYDATA_OK) {
        return code;
    }
    device->x = take(rest, PASSKEYDATA_COORDINATE_BYTES);
    if (device->x == NULL) {
        return PASSKEYDATA_E_SIZE;
    }
    code = take_fixed(rest, key_middle, sizeof key_middle);
    if (code != PASSKEYDATA_OK) {
        return code;
    }
    device->y = take(rest, PASSKEYDATA_COORDINATE_BYTES);
    return device->y == NULL ? PASSKEYDATA_E_SIZE : PASSKEYDATA_OK;
}

static passkeydata_code read_new_key(reader *rest, passkeydata_device *device) {
    const uint8_t *id_size;
    uint32_t size;
    device->model = take(rest, PASSKEYDATA_MODEL_BYTES);
    id_size = take(rest, ID_SIZE_BYTES);
    if (device->model == NULL || id_size == NULL) {
        return PASSKEYDATA_E_SIZE;
    }
    size = number(id_size, ID_SIZE_BYTES);
    if (size > PASSKEYDATA_ID_MAX_BYTES) {
        return PASSKEYDATA_E_SIZE;
    }
    device->id = take(rest, size);
    if (device->id == NULL) {
        return PASSKEYDATA_E_SIZE;
    }
    device->id_size = size & UINT16_MAX;
    return read_key(rest, device);
}

static passkeydata_code read_all(reader *rest, passkeydata_device *device) {
    const uint8_t *flags;
    const uint8_t *counter;
    device->address_hash = take(rest, PASSKEYDATA_ADDRESS_HASH_BYTES);
    flags = take(rest, FLAGS_BYTES);
    counter = take(rest, COUNTER_BYTES);
    if (device->address_hash == NULL || flags == NULL || counter == NULL) {
        return PASSKEYDATA_E_SIZE;
    }
    device->flags = flags[0];
    device->counter = number(counter, COUNTER_BYTES);
    if ((device->flags & PASSKEYDATA_NEW_KEY) != 0) {
        passkeydata_code code = read_new_key(rest, device);
        if (code != PASSKEYDATA_OK) {
            return code;
        }
    }
    return (rest->left > 0) == ((device->flags & PASSKEYDATA_MORE) != 0) ? PASSKEYDATA_OK : PASSKEYDATA_E_SIZE;
}

passkeydata_code passkeydata_device_read(const uint8_t *bytes, size_t size, passkeydata_device *device) {
    reader rest = {bytes, size};
    passkeydata_code code;
    if (device == NULL) {
        return PASSKEYDATA_E_ARG;
    }
    *device = (passkeydata_device){0};
    if (bytes == NULL) {
        return PASSKEYDATA_E_ARG;
    }
    code = read_all(&rest, device);
    if (code != PASSKEYDATA_OK) {
        *device = (passkeydata_device){0};
    }
    return code;
}
