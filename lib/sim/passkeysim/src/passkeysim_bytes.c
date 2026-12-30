#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/bytes.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/sim/passkeysim/src/passkeysim_internal.h"

enum { PRESENT = 0x01, VERIFIED = 0x04, MAY_BACK_UP = 0x08, BACKED_UP = 0x10, NEW_KEY = 0x40 };
enum { BITS_OF_SIGN = 6, SIGN_MOST = 63 };

static const uint8_t key_head[] = {0xa5, 0x01, 0x02, 0x03, 0x26, 0x20, 0x01, 0x21, 0x58, 0x20};
static const uint8_t key_middle[] = {0x22, 0x58, 0x20};

static const char own_page[] = ",\"crossOrigin\":false}";
static const char foreign_frame[] = ",\"crossOrigin\":true,\"topOrigin\":\"https://frame.example\"}";

static void put(core_buf_t *into, const char *text) {
    core_buf_put_str(into, core_str_from_cstr(text));
}

static void put_base64url(core_buf_t *into, const uint8_t *bytes, size_t size) {
    static const char signs[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    uint32_t bits = 0;
    uint32_t held = 0;
    for (size_t at = 0; at < size; at++) {
        bits = (bits << CORE_BITS_OF_BYTE | bytes[at]) & UINT16_MAX;
        for (held += CORE_BITS_OF_BYTE; held >= BITS_OF_SIGN; held -= BITS_OF_SIGN) {
            core_buf_put_char(into, signs[bits >> (held - BITS_OF_SIGN) & SIGN_MOST]);
        }
    }
    if (held > 0) {
        core_buf_put_char(into, signs[bits << (BITS_OF_SIGN - held) & SIGN_MOST]);
    }
}

bool passkeysim_client_write(const passkeysim_call *call) {
    const passkeysim_request *request = call->request;
    bool old = request->fault == PASSKEYSIM_OLD_CHALLENGE;
    passkeysim_answer *answer = call->answer;
    core_buf_t into;
    CORE_BUF_START(&into, answer->client);
    put(&into, call->new_key ? "{\"type\":\"webauthn.create\"" : "{\"type\":\"webauthn.get\"");
    put(&into, ",\"challenge\":\"");
    put_base64url(&into, old ? call->device->challenge : request->challenge,
                  old ? call->device->challenge_size : request->challenge_size);
    put(&into, "\",\"origin\":\"");
    core_buf_put_str(&into, request->origin);
    put(&into, request->fault == PASSKEYSIM_OTHER_ORIGIN ? ".other.example\"" : "\"");
    put(&into, request->fault == PASSKEYSIM_FOREIGN_FRAME ? foreign_frame : own_page);
    answer->client_size = core_buf_len(&into);
    return !core_buf_overflow(&into);
}

static uint8_t flags_of(const passkeysim_call *call) {
    uint8_t flags = PRESENT | VERIFIED;
    if (call->new_key) {
        flags |= NEW_KEY;
    }
    if (call->device->kind == PASSKEYSIM_SYNCED) {
        flags |= MAY_BACK_UP | BACKED_UP;
    }
    if (call->request->fault == PASSKEYSIM_WRONG_BACKUP) {
        flags = (flags | BACKED_UP) & (UINT8_MAX ^ MAY_BACK_UP);
    }
    if (call->request->fault == PASSKEYSIM_NOT_VERIFIED) {
        flags &= UINT8_MAX ^ VERIFIED;
    }
    return flags;
}

static void put_address_hash(core_buf_t *into, const passkeysim_call *call) {
    uint8_t hash[SHA256_BYTES];
    memcpy(hash, call->key.address_hash, sizeof hash);
    if (call->request->fault == PASSKEYSIM_OTHER_ADDRESS) {
        (void)sha256_of(call->key.address_hash, sizeof call->key.address_hash, hash);
    }
    core_buf_put(into, hash, sizeof hash);
}

static void put_flags_and_counter(core_buf_t *into, const passkeysim_call *call) {
    uint8_t bytes[1 + sizeof(uint32_t)] = {flags_of(call)};
    core_store_be32(bytes + 1, call->key.counter);
    core_buf_put(into, bytes, sizeof bytes);
}

static void put_new_key(core_buf_t *into, const passkeysim_call *call) {
    static const uint8_t id_size[] = {0, PASSKEYSIM_ID_BYTES};
    core_buf_put(into, call->device->model, sizeof call->device->model);
    core_buf_put(into, id_size, sizeof id_size);
    core_buf_put(into, call->key.id, sizeof call->key.id);
    core_buf_put(into, key_head, sizeof key_head);
    core_buf_put(into, call->made.x, sizeof call->made.x);
    core_buf_put(into, key_middle, sizeof key_middle);
    core_buf_put(into, call->made.y, sizeof call->made.y);
}

bool passkeysim_device_write(const passkeysim_call *call) {
    char room[PASSKEYSIM_DEVICE_DATA_MAX + 1];
    core_buf_t into;
    CORE_BUF_START(&into, room);
    put_address_hash(&into, call);
    put_flags_and_counter(&into, call);
    if (call->new_key) {
        put_new_key(&into, call);
    }
    memcpy(call->answer->device, room, core_buf_len(&into));
    call->answer->device_size = core_buf_len(&into);
    return !core_buf_overflow(&into);
}

bool passkeysim_digest_write(passkeysim_call *call) {
    const passkeysim_answer *answer = call->answer;
    uint8_t message[PASSKEYSIM_DEVICE_DATA_MAX + SHA256_BYTES];
    memcpy(message, answer->device, answer->device_size);
    return sha256_of(answer->client, answer->client_size, message + answer->device_size) &&
           sha256_of(message, answer->device_size + SHA256_BYTES, call->digest);
}
