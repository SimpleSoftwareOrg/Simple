#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/edge/passkeycheck/passkeycheck.h"
#include "lib/edge/passkeycheck/tests/passkeycheck_kit.h"

enum { VERIFIED_EXAMPLE = 4, PARTS = 3, STEP = 3, SEEN = PASSKEYDATA_PRESENT | PASSKEYDATA_VERIFIED };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void change(uint8_t *bytes, size_t size, const uint8_t *step) {
    bytes[step[1] % size] ^= step[2];
}

static void change_parts(passkeycheck_kit *kit, const uint8_t *data, size_t size) {
    for (size_t index = 0; index + STEP <= size; index += STEP) {
        switch (data[index] % PARTS) {
        case 0:
            change((uint8_t *)kit->client, kit->client_size, data + index);
            break;
        case 1:
            change(kit->device, kit->device_size, data + index);
            break;
        default:
            change(kit->signature, kit->signature_size, data + index);
        }
    }
}

static void check_touch(const uint8_t *data, size_t size) {
    static passkeycheck_kit good;
    passkeycheck_kit *kit = &passkeycheck_kit_now;
    passkeycheck_code code;
    bool same;
    passkeycheck_kit_used_example(&passkeycheck_examples[VERIFIED_EXAMPLE]);
    good = *kit;
    change_parts(kit, data, size);
    same = memcmp(good.client, kit->client, kit->client_size) == 0 &&
           memcmp(good.device, kit->device, kit->device_size) == 0 &&
           memcmp(good.signature, kit->signature, kit->signature_size) == 0;
    code = passkeycheck_kit_touch();
    require((code == PASSKEYCHECK_OK) == same);
    require(code != PASSKEYCHECK_E_ARG && code != PASSKEYCHECK_E_INTERNAL && code != PASSKEYCHECK_E_POINT);
    require(same || (kit->used.counter == 0 && kit->used.flags == 0));
}

static void check_new(void) {
    passkeycheck_kit *kit = &passkeycheck_kit_now;
    const uint8_t *flags = kit->device + PASSKEYCHECK_KIT_FLAGS_AT;
    passkeycheck_code code = passkeycheck_kit_new();
    require(code != PASSKEYCHECK_E_ARG && code != PASSKEYCHECK_E_INTERNAL);
    if (code != PASSKEYCHECK_OK) {
        require(kit->made.key_id == NULL && kit->made.id_size == 0 && kit->made.flags == 0);
        return;
    }
    require((*flags & SEEN) == SEEN && (*flags & PASSKEYDATA_NEW_KEY) != 0 && kit->made.flags == *flags);
    require(kit->made.key_id == kit->device + PASSKEYCHECK_KIT_ID_AT);
    require(kit->made.id_size >= PASSKEYCHECK_ID_LEAST && kit->made.id_size <= PASSKEYDATA_ID_MAX_BYTES);
}

static void check_changed_new(const uint8_t *data, size_t size) {
    passkeycheck_kit *kit = &passkeycheck_kit_now;
    passkeycheck_kit_made_example(&passkeycheck_examples[data[0] % PASSKEYCHECK_EXAMPLES]);
    for (size_t index = 1; index + STEP <= size; index += STEP) {
        size_t place = (data[index] * 256u + data[index + 1]) % kit->device_size;
        kit->device[place] ^= data[index + 2];
    }
    check_new();
}

static void check_raw(const uint8_t *data, size_t size) {
    passkeycheck_kit *kit = &passkeycheck_kit_now;
    size_t device_size = size < sizeof kit->device ? size : sizeof kit->device;
    size_t client_size = size < sizeof kit->client ? size : sizeof kit->client;
    passkeycheck_kit_made_example(&passkeycheck_examples[VERIFIED_EXAMPLE]);
    memcpy(kit->device, data, device_size);
    kit->device_size = device_size;
    check_new();
    passkeycheck_kit_made_example(&passkeycheck_examples[VERIFIED_EXAMPLE]);
    memcpy(kit->client, data, client_size);
    kit->client_size = client_size;
    check_new();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0) {
        return 0;
    }
    check_touch(data, size);
    check_changed_new(data, size);
    check_raw(data, size);
    return 0;
}
