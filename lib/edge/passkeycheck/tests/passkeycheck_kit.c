#include "lib/edge/passkeycheck/tests/passkeycheck_kit.h"

#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/narrow.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/sim/testfit/testfit.h"
#include "mbedtls/ecdsa.h"
#include "mbedtls/platform.h"

enum { POOL_BYTES = 262144, POOL_ALIGN = 16, SCALAR_BYTES = 32, HIGH_NIBBLE = 16 };

passkeycheck_kit passkeycheck_kit_now;

const passkeycheck_wish passkeycheck_kit_good_touch = {
    .type = "webauthn.get",
    .challenge = "AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8",
    .origin = "https://door.example",
    .behind = ",\"crossOrigin\":false",
    .counter = PASSKEYCHECK_KIT_COUNTER + 1,
    .flags = PASSKEYDATA_PRESENT | PASSKEYDATA_VERIFIED};

const passkeycheck_wish passkeycheck_kit_good_new = {
    .type = "webauthn.create",
    .challenge = "AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8",
    .origin = "https://door.example",
    .behind = ",\"crossOrigin\":false",
    .counter = 1,
    .id_size = 32,
    .flags = PASSKEYDATA_PRESENT | PASSKEYDATA_VERIFIED | PASSKEYDATA_NEW_KEY};

static const char invented_scalar[] = "c9afa9d845ba75166b5c215767b1d6934e50c3db36e89b127b8a622b120f6721";
static const char point_x[] = "60fed4ba255a9d31c961eb74c6356d68c049b8923b61fa6ce669622e60f29fb6";
static const char point_y[] = "7903fe1008b8bc99a41ae9e95628bc64f2f1b20c2d7e9f5177a3c294d4462299";

static const uint8_t key_head[] = {0xa5, 0x01, 0x02, 0x03, 0x26, 0x20, 0x01, 0x21, 0x58, 0x20};
static const uint8_t key_middle[] = {0x22, 0x58, 0x20};

static _Alignas(POOL_ALIGN) uint8_t pool[POOL_BYTES];
static size_t pool_used;
static passkeycheck_work work;

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void *pool_calloc(size_t count, size_t size) {
    size_t bytes = (count * size + POOL_ALIGN - 1) / POOL_ALIGN * POOL_ALIGN;
    if (bytes > POOL_BYTES - pool_used) {
        return NULL;
    }
    pool_used += bytes;
    return memset(pool + pool_used - bytes, 0, bytes);
}

static void pool_free(void *payload) {
    (void)payload;
}

static int next_bytes(void *state, unsigned char *bytes, size_t size) {
    uint32_t *number = state;
    for (size_t index = 0; index < size; index++) {
        *number = *number * 1103515245u + 12345u;
        bytes[index] = *number >> 16 & UINT8_MAX;
    }
    return 0;
}

static uint32_t nibble(char digit) {
    static const char digits[HIGH_NIBBLE + 1] = "0123456789abcdef";
    uint32_t value = 0;
    while (value < HIGH_NIBBLE && digits[value] != digit) {
        value++;
    }
    require(value < HIGH_NIBBLE);
    return value;
}

size_t passkeycheck_kit_bytes(const char *digits, uint8_t *bytes, size_t room) {
    size_t size = strlen(digits) / 2;
    if (size > room) {
        return 0;
    }
    for (size_t index = 0; index < size; index++) {
        uint8_t byte = 0;
        require(core_narrow_u8(nibble(digits[2 * index]) * HIGH_NIBBLE + nibble(digits[2 * index + 1]), &byte));
        bytes[index] = byte;
    }
    return size;
}

static void put(core_buf_t *into, const char *text) {
    core_buf_put_str(into, core_str_from_cstr(text));
}

static bool write_client(const passkeycheck_wish *wish) {
    passkeycheck_kit *kit = &passkeycheck_kit_now;
    core_buf_t into;
    CORE_BUF_START(&into, kit->client);
    put(&into, "{\"type\":\"");
    put(&into, wish->type);
    put(&into, "\",\"challenge\":\"");
    put(&into, wish->challenge);
    put(&into, "\",\"origin\":\"");
    put(&into, wish->origin);
    put(&into, "\"");
    put(&into, wish->behind);
    put(&into, "}");
    kit->client_size = core_buf_len(&into);
    return !core_buf_overflow(&into);
}

static void write_new_key(core_buf_t *into, uint32_t id_size) {
    static uint8_t key_id[PASSKEYCHECK_KIT_DEVICE];
    static const uint8_t model[PASSKEYDATA_MODEL_BYTES] = {0x4d, 0x4f};
    const passkeycheck_passkey *stored = &passkeycheck_kit_now.stored;
    const uint8_t size[] = {id_size >> 8 & UINT8_MAX, id_size & UINT8_MAX};
    for (uint32_t index = 0; index < id_size; index++) {
        key_id[index] = testfit_low_u8(index + 0x91u);
    }
    core_buf_put(into, model, sizeof model);
    core_buf_put(into, size, sizeof size);
    core_buf_put(into, key_id, id_size);
    core_buf_put(into, key_head, sizeof key_head);
    core_buf_put(into, stored->key.x, sizeof stored->key.x);
    core_buf_put(into, key_middle, sizeof key_middle);
    core_buf_put(into, stored->key.y, sizeof stored->key.y);
}

static void write_head(core_buf_t *into, const passkeycheck_wish *wish) {
    static const char address[] = "door.example";
    const uint32_t counter = wish->counter;
    const uint8_t head[] = {wish->flags, counter >> 24, counter >> 16 & UINT8_MAX, counter >> 8 & UINT8_MAX,
                            counter & UINT8_MAX};
    uint8_t hash[SHA256_BYTES];
    require(sha256_of(address, strlen(address), hash));
    core_buf_put(into, hash, sizeof hash);
    core_buf_put(into, head, sizeof head);
}

static bool write_device(const passkeycheck_wish *wish) {
    static const uint8_t behind[PASSKEYCHECK_KIT_DEVICE] = {0xa0};
    static char room[PASSKEYCHECK_KIT_DEVICE + 1];
    passkeycheck_kit *kit = &passkeycheck_kit_now;
    core_buf_t into;
    CORE_BUF_START(&into, room);
    write_head(&into, wish);
    if ((wish->flags & PASSKEYDATA_NEW_KEY) != 0) {
        write_new_key(&into, wish->id_size);
    }
    core_buf_put(&into, behind, wish->more);
    kit->device_size = core_buf_len(&into);
    memcpy(kit->device, room, kit->device_size);
    return !core_buf_overflow(&into);
}

static void write_question(void) {
    passkeycheck_kit *kit = &passkeycheck_kit_now;
    for (uint8_t index = 0; index < PASSKEYCHECK_CHALLENGE_BYTES; index++) {
        kit->challenge[index] = index;
    }
    kit->question = (passkeycheck_question){.address = core_str_from_cstr("door.example"),
                                            .origin = core_str_from_cstr("https://door.example"),
                                            .challenge = kit->challenge,
                                            .stored = &kit->stored};
    kit->stored = (passkeycheck_passkey){.counter = PASSKEYCHECK_KIT_COUNTER};
    require(passkeycheck_kit_bytes(point_x, kit->stored.key.x, ES256_COORDINATE_BYTES) == ES256_COORDINATE_BYTES);
    require(passkeycheck_kit_bytes(point_y, kit->stored.key.y, ES256_COORDINATE_BYTES) == ES256_COORDINATE_BYTES);
}

void passkeycheck_kit_build(const passkeycheck_wish *wish) {
    write_question();
    require(write_client(wish));
    require(write_device(wish));
}

static bool sign_digest(const uint8_t *digest) {
    passkeycheck_kit *kit = &passkeycheck_kit_now;
    uint8_t scalar[SCALAR_BYTES];
    uint32_t state = 1;
    mbedtls_ecp_keypair pair;
    bool good;
    pool_used = 0;
    if (mbedtls_platform_set_calloc_free(pool_calloc, pool_free) != 0) {
        return false;
    }
    mbedtls_ecp_keypair_init(&pair);
    good = passkeycheck_kit_bytes(invented_scalar, scalar, sizeof scalar) == sizeof scalar &&
           mbedtls_ecp_read_key(MBEDTLS_ECP_DP_SECP256R1, &pair, scalar, sizeof scalar) == 0 &&
           mbedtls_ecdsa_write_signature(&pair, MBEDTLS_MD_SHA256, digest, SHA256_BYTES, kit->signature,
                                         sizeof kit->signature, &kit->signature_size, next_bytes, &state) == 0;
    mbedtls_ecp_keypair_free(&pair);
    return good;
}

void passkeycheck_kit_sign(void) {
    static uint8_t message[PASSKEYCHECK_KIT_DEVICE + SHA256_BYTES];
    passkeycheck_kit *kit = &passkeycheck_kit_now;
    uint8_t digest[SHA256_BYTES];
    memcpy(message, kit->device, kit->device_size);
    require(sha256_of(kit->client, kit->client_size, message + kit->device_size));
    require(sha256_of(message, kit->device_size + SHA256_BYTES, digest));
    require(sign_digest(digest));
}

static void write_answer(void) {
    passkeycheck_kit *kit = &passkeycheck_kit_now;
    kit->answer = (passkeycheck_answer){.client = {kit->client, kit->client_size},
                                        .device = {kit->device, kit->device_size},
                                        .signature = {kit->signature, kit->signature_size}};
}

passkeycheck_code passkeycheck_kit_touch(void) {
    passkeycheck_kit *kit = &passkeycheck_kit_now;
    write_answer();
    memset(&kit->used, 0xff, sizeof kit->used);
    return passkeycheck_touch(&kit->question, &kit->answer, &work, &kit->used);
}

passkeycheck_code passkeycheck_kit_new(void) {
    passkeycheck_kit *kit = &passkeycheck_kit_now;
    write_answer();
    kit->answer.signature = (es256_bytes_t){NULL, 0};
    kit->question.stored = NULL;
    memset(&kit->made, 0xff, sizeof kit->made);
    return passkeycheck_new(&kit->question, &kit->answer, &work, &kit->made);
}

static void take_example(const char *client, const char *device, const char *challenge) {
    passkeycheck_kit *kit = &passkeycheck_kit_now;
    kit->client_size = strlen(client);
    memcpy(kit->client, client, kit->client_size);
    kit->device_size = passkeycheck_kit_bytes(device, kit->device, sizeof kit->device);
    require(passkeycheck_kit_bytes(challenge, kit->challenge, sizeof kit->challenge) == sizeof kit->challenge);
    kit->question = (passkeycheck_question){.address = core_str_from_cstr("example.org"),
                                            .origin = core_str_from_cstr("https://example.org"),
                                            .challenge = kit->challenge,
                                            .stored = &kit->stored};
}

void passkeycheck_kit_used_example(const passkeycheck_example *example) {
    passkeycheck_kit *kit = &passkeycheck_kit_now;
    uint32_t id_size;
    const uint8_t *key;
    require(passkeycheck_kit_bytes(example->made_device, kit->device, sizeof kit->device) > PASSKEYCHECK_KIT_ID_AT);
    id_size = kit->device[PASSKEYCHECK_KIT_ID_AT - 2] * 256u + kit->device[PASSKEYCHECK_KIT_ID_AT - 1];
    key = kit->device + PASSKEYCHECK_KIT_ID_AT + id_size + sizeof key_head;
    kit->stored = (passkeycheck_passkey){.flags = kit->device[PASSKEYCHECK_KIT_FLAGS_AT]};
    memcpy(kit->stored.key.x, key, sizeof kit->stored.key.x);
    memcpy(kit->stored.key.y, key + ES256_COORDINATE_BYTES + sizeof key_middle, sizeof kit->stored.key.y);
    take_example(example->used_client, example->used_device, example->used_challenge);
    kit->signature_size = passkeycheck_kit_bytes(example->signature, kit->signature, sizeof kit->signature);
}

void passkeycheck_kit_made_example(const passkeycheck_example *example) {
    take_example(example->made_client, example->made_device, example->made_challenge);
}
