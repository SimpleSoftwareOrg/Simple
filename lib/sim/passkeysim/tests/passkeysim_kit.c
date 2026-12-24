#include "lib/sim/passkeysim/tests/passkeysim_kit.h"

#include <string.h>

#include "mbedtls/ecdsa.h"
#include "mbedtls/platform.h"
#include "mbedtls/sha256.h"

enum { POOL_BYTES = 262144, DIGEST = 32, BACKUP = PASSKEYDATA_MAY_BACK_UP | PASSKEYDATA_BACKED_UP };

typedef struct view {
    passkeydata_client client;
    passkeydata_device device;
    char scratch[PASSKEYDATA_SCRATCH_BYTES];
} view;

static _Alignas(16) uint8_t pool[POOL_BYTES];
static size_t pool_used;

static void *pool_calloc(size_t count, size_t size) {
    size_t bytes = (count * size + 15) / 16 * 16;
    if (bytes > POOL_BYTES - pool_used) {
        return NULL;
    }
    pool_used += bytes;
    return memset(pool + pool_used - bytes, 0, bytes);
}

static void pool_free(void *payload) {
    (void)payload;
}

passkeysim_request passkeysim_kit_request(uint8_t first_byte, passkeysim_fault fault) {
    static uint8_t challenges[256][DIGEST];
    uint8_t *challenge = challenges[first_byte];
    memset(challenge, 0xb7, DIGEST);
    challenge[0] = first_byte;
    return (passkeysim_request){.address = core_str_from_cstr("door.example"),
                                .origin = core_str_from_cstr("https://door.example"),
                                .challenge = challenge,
                                .challenge_size = DIGEST,
                                .fault = fault};
}

static bool read_answer(const passkeysim_answer *answer, view *read) {
    core_str_t text = {answer->client, answer->client_size};
    return passkeydata_client_read(text, read->scratch, sizeof read->scratch, &read->client) == PASSKEYDATA_OK &&
           passkeydata_device_read(answer->device, answer->device_size, &read->device) == PASSKEYDATA_OK;
}

static uint32_t client_differences(const passkeydata_client *left, const passkeydata_client *right) {
    uint32_t found = core_str_eq(left->type, right->type) ? 0u : PASSKEYSIM_KIT_TYPE;
    found |= core_str_eq(left->challenge, right->challenge) ? 0u : PASSKEYSIM_KIT_CHALLENGE;
    found |= core_str_eq(left->origin, right->origin) ? 0u : PASSKEYSIM_KIT_ORIGIN;
    return found | (left->cross_origin == right->cross_origin && core_str_eq(left->top_origin, right->top_origin)
                        ? 0u
                        : PASSKEYSIM_KIT_FRAME);
}

static uint32_t flag_differences(uint32_t changed) {
    uint32_t found = (changed & PASSKEYDATA_VERIFIED) != 0 ? PASSKEYSIM_KIT_VERIFIED : 0u;
    found |= (changed & BACKUP) != 0 ? PASSKEYSIM_KIT_BACKUP : 0u;
    return found | ((changed & ~(uint32_t)(PASSKEYDATA_VERIFIED | BACKUP)) != 0 ? PASSKEYSIM_KIT_OTHER_FLAGS : 0u);
}

uint32_t passkeysim_kit_differences(const passkeysim_answer *left, const passkeysim_answer *right) {
    enum { FIXED = 37 };
    static view first;
    static view second;
    uint32_t found;
    if (!read_answer(left, &first) || !read_answer(right, &second) || left->device_size != right->device_size) {
        return PASSKEYSIM_KIT_UNREAD;
    }
    found = client_differences(&first.client, &second.client);
    found |= flag_differences((uint32_t)first.device.flags ^ second.device.flags);
    found |= memcmp(first.device.address_hash, second.device.address_hash, DIGEST) == 0 ? 0u : PASSKEYSIM_KIT_ADDRESS;
    found |= first.device.counter == second.device.counter ? 0u : PASSKEYSIM_KIT_COUNTER;
    return found | (memcmp(left->id, right->id, sizeof left->id) == 0 &&
                            memcmp(left->device + FIXED, right->device + FIXED, left->device_size - FIXED) == 0
                        ? 0u
                        : PASSKEYSIM_KIT_KEY);
}

static bool verify(const passkeydata_device *key, const uint8_t *digest, const passkeysim_answer *touched) {
    uint8_t point[1 + 2 * DIGEST] = {4};
    mbedtls_ecdsa_context context;
    bool good;
    memcpy(point + 1, key->x, DIGEST);
    memcpy(point + 1 + DIGEST, key->y, DIGEST);
    mbedtls_ecdsa_init(&context);
    good = mbedtls_ecp_group_load(&context.MBEDTLS_PRIVATE(grp), MBEDTLS_ECP_DP_SECP256R1) == 0 &&
           mbedtls_ecp_point_read_binary(&context.MBEDTLS_PRIVATE(grp), &context.MBEDTLS_PRIVATE(Q), point,
                                         sizeof point) == 0 &&
           mbedtls_ecp_check_pubkey(&context.MBEDTLS_PRIVATE(grp), &context.MBEDTLS_PRIVATE(Q)) == 0 &&
           mbedtls_ecdsa_read_signature(&context, digest, DIGEST, touched->signature, touched->signature_size) == 0;
    mbedtls_ecdsa_free(&context);
    return good;
}

bool passkeysim_kit_signature_good(const passkeysim_answer *made, const passkeysim_answer *touched) {
    static uint8_t message[PASSKEYSIM_DEVICE_DATA_MAX + DIGEST];
    static view read;
    uint8_t digest[DIGEST];
    pool_used = 0;
    memcpy(message, touched->device, touched->device_size);
    return read_answer(made, &read) && read.device.x != NULL &&
           mbedtls_platform_set_calloc_free(pool_calloc, pool_free) == 0 &&
           mbedtls_sha256((const uint8_t *)touched->client, touched->client_size, message + touched->device_size, 0) ==
               0 &&
           mbedtls_sha256(message, touched->device_size + DIGEST, digest, 0) == 0 &&
           verify(&read.device, digest, touched);
}
