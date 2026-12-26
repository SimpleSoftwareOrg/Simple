#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/passkeydata/passkeydata.h"

enum { HEAD = 37, KEY_HEAD = 10, KEY_MIDDLE = 3, ROOM = 1400 };

static const uint8_t key_head[KEY_HEAD] = {0xa5, 0x01, 0x02, 0x03, 0x26, 0x20, 0x01, 0x21, 0x58, 0x20};
static const uint8_t key_middle[KEY_MIDDLE] = {0x22, 0x58, 0x20};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static size_t new_key_size(const uint8_t *bytes, const passkeydata_device *device) {
    require(device->model == bytes + HEAD && device->id == device->model + PASSKEYDATA_MODEL_BYTES + 2);
    require(device->id_size <= PASSKEYDATA_ID_MAX_BYTES && device->id_size == device->id[-2] * 256 + device->id[-1]);
    require(device->x == device->id + device->id_size + KEY_HEAD);
    require(device->y == device->x + PASSKEYDATA_COORDINATE_BYTES + KEY_MIDDLE);
    require(memcmp(device->x - KEY_HEAD, key_head, KEY_HEAD) == 0);
    require(memcmp(device->y - KEY_MIDDLE, key_middle, KEY_MIDDLE) == 0);
    return PASSKEYDATA_MODEL_BYTES + 2u + device->id_size + PASSKEYDATA_KEY_BYTES;
}

static bool check(const uint8_t *bytes, size_t size) {
    passkeydata_device device;
    size_t wanted = HEAD;
    if (passkeydata_device_read(bytes, size, &device) != PASSKEYDATA_OK) {
        require(device.address_hash == NULL && device.id == NULL && device.x == NULL && device.flags == 0);
        return false;
    }
    require(device.address_hash == bytes && device.flags == bytes[PASSKEYDATA_ADDRESS_HASH_BYTES]);
    if ((device.flags & PASSKEYDATA_NEW_KEY) != 0) {
        wanted += new_key_size(bytes, &device);
    }
    require((device.flags & PASSKEYDATA_MORE) != 0 ? size > wanted : size == wanted);
    return true;
}

static void check_made(const uint8_t *data, size_t size) {
    static uint8_t made[ROOM];
    uint8_t *key;
    size_t id_size = (data[0] * 256u + data[1]) % 1040u;
    size_t whole = HEAD + PASSKEYDATA_MODEL_BYTES + 2 + id_size + PASSKEYDATA_KEY_BYTES;
    for (size_t at = 0; at < sizeof made; at++) {
        made[at] = data[at % size];
    }
    made[PASSKEYDATA_ADDRESS_HASH_BYTES] = (uint8_t)((data[2] & ~PASSKEYDATA_MORE) | PASSKEYDATA_NEW_KEY);
    made[HEAD + PASSKEYDATA_MODEL_BYTES] = (uint8_t)(id_size >> 8);
    made[HEAD + PASSKEYDATA_MODEL_BYTES + 1] = (uint8_t)id_size;
    key = made + whole - PASSKEYDATA_KEY_BYTES;
    memcpy(key, key_head, KEY_HEAD);
    memcpy(key + KEY_HEAD + PASSKEYDATA_COORDINATE_BYTES, key_middle, KEY_MIDDLE);
    require(check(made, whole) == (id_size <= PASSKEYDATA_ID_MAX_BYTES));
    require(!check(made, whole - 1 - data[0] % 100u));
    require(!check(made, whole + 1));
    made[data[1] % ROOM] ^= data[2];
    (void)check(made, whole);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    (void)check(data, size);
    if (size >= 3) {
        check_made(data, size);
    }
    return 0;
}
