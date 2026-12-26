#include "lib/edge/passkeycheck/src/passkeycheck_steps.h"

#include <stdbool.h>
#include <string.h>

#include "lib/fmt/claims/claims.h"
#include "lib/fmt/sha256/sha256.h"

_Static_assert(PASSKEYCHECK_HASH_BYTES == SHA256_BYTES && PASSKEYCHECK_HASH_BYTES == PASSKEYDATA_ADDRESS_HASH_BYTES,
               "every hash here is a SHA-256");

static bool challenge_same(core_str_t text, const uint8_t *wanted) {
    uint8_t got[PASSKEYCHECK_CHALLENGE_BYTES] = {0};
    uint32_t difference = 0;
    size_t size = 0;
    if (claims_decode(text, got, sizeof got, &size) != CLAIMS_OK || size != sizeof got) {
        return false;
    }
    for (size_t index = 0; index < sizeof got; index++) {
        difference |= (uint32_t)(got[index] ^ wanted[index]);
    }
    return difference == 0;
}

passkeycheck_code passkeycheck_client_step(const passkeycheck_question *question, core_str_t text, const char *type,
                                           passkeycheck_work *work) {
    passkeydata_client client;
    if (passkeydata_client_read(text, work->scratch, sizeof work->scratch, &client) != PASSKEYDATA_OK) {
        return PASSKEYCHECK_E_CLIENT;
    }
    if (!core_str_eq(client.type, core_str_from_cstr(type))) {
        return PASSKEYCHECK_E_TYPE;
    }
    if (!challenge_same(client.challenge, question->challenge)) {
        return PASSKEYCHECK_E_CHALLENGE;
    }
    if (!core_str_eq(client.origin, question->origin)) {
        return PASSKEYCHECK_E_ORIGIN;
    }
    return client.cross_origin || client.top_origin.ptr != NULL ? PASSKEYCHECK_E_FRAME : PASSKEYCHECK_OK;
}

static passkeycheck_code flags_step(uint8_t flags) {
    if ((flags & PASSKEYDATA_PRESENT) == 0) {
        return PASSKEYCHECK_E_NOT_PRESENT;
    }
    if ((flags & PASSKEYDATA_VERIFIED) == 0) {
        return PASSKEYCHECK_E_NOT_VERIFIED;
    }
    return (flags & (PASSKEYDATA_MAY_BACK_UP | PASSKEYDATA_BACKED_UP)) == PASSKEYDATA_BACKED_UP
               ? PASSKEYCHECK_E_BACKUP
               : PASSKEYCHECK_OK;
}

passkeycheck_code passkeycheck_device_step(const passkeycheck_question *question, es256_bytes_t bytes,
                                           passkeydata_device *device) {
    uint8_t hash[PASSKEYCHECK_HASH_BYTES];
    passkeydata_code code = passkeydata_device_read(bytes.bytes, bytes.size, device);
    if (code != PASSKEYDATA_OK) {
        return code == PASSKEYDATA_E_KEY_FORM ? PASSKEYCHECK_E_KEY_FORM : PASSKEYCHECK_E_DEVICE;
    }
    if (!sha256_of(question->address.ptr, question->address.len, hash)) {
        return PASSKEYCHECK_E_INTERNAL;
    }
    return memcmp(device->address_hash, hash, sizeof hash) == 0 ? flags_step(device->flags) : PASSKEYCHECK_E_ADDRESS;
}
