#include <string.h>

#include "lib/io/rs256/rs256.h"
#include "mbedtls/platform.h"
#include "mbedtls/rsa.h"
#include "mbedtls/sha256.h"

enum {
    ARENA_ALIGN = 16,
    ARENA_HEADER = 16,
    MBEDTLS_HIGH_LEVEL_MASK = 0x7F80,
    BYTE_BITS = 8,
    TOP_BYTE_SHIFT = (RS256_EXPONENT_MAX_BYTES - 1) * BYTE_BITS
};

typedef struct arena_t {
    uint8_t *base;
    size_t cap;
    size_t used;
    bool refused;
    bool open;
} arena_t;

static arena_t arena;

static size_t skew_of(const void *work) {
    uintptr_t place = 0;
    memcpy(&place, &work, sizeof place);
    return (ARENA_ALIGN - place % ARENA_ALIGN) % ARENA_ALIGN;
}

static void arena_open(const rs256_room *room) {
    size_t skew = skew_of(room->work);
    arena.base = room->work;
    arena.cap = room->cap;
    arena.used = skew < room->cap ? skew : room->cap;
    arena.refused = false;
    arena.open = true;
}

static bool block_bytes(size_t count, size_t size, size_t *bytes) {
    size_t payload;
    if (__builtin_mul_overflow(count, size, &payload) ||
        __builtin_add_overflow(payload, ARENA_ALIGN - 1 + ARENA_HEADER, &payload)) {
        return false;
    }
    *bytes = payload / ARENA_ALIGN * ARENA_ALIGN;
    return true;
}

static void *arena_calloc(size_t count, size_t size) {
    size_t bytes;
    uint8_t *block;
    if (!arena.open) return NULL;
    if (!block_bytes(count, size, &bytes) || bytes > arena.cap - arena.used) {
        arena.refused = true;
        return NULL;
    }
    block = arena.base + arena.used;
    memset(block, 0, bytes);
    memcpy(block, &bytes, sizeof bytes);
    arena.used += bytes;
    return block + ARENA_HEADER;
}

static void arena_free(void *payload) {
    (void)payload;
}

static size_t exponent_bytes(uint32_t exponent, uint8_t out[RS256_EXPONENT_MAX_BYTES]) {
    size_t len = 0;
    for (int32_t shift = TOP_BYTE_SHIFT; shift >= 0; shift -= BYTE_BITS) {
        uint8_t byte = (exponent >> shift) & UINT8_MAX;
        if (len == 0 && byte == 0) continue;
        out[len] = byte;
        len++;
    }
    return len;
}

static rs256_rc_t verify_code(int ret) {
    unsigned magnitude = ret < 0 ? (unsigned)-ret : 0U;
    if (ret == 0) {
        return RS256_OK;
    }
    if (ret == MBEDTLS_ERR_RSA_VERIFY_FAILED || (magnitude & MBEDTLS_HIGH_LEVEL_MASK) ==
                                                     (unsigned)-MBEDTLS_ERR_RSA_PUBLIC_FAILED) {
        return RS256_E_BAD;
    }
    return RS256_E_CRYPTO;
}

static rs256_rc_t rsa_steps(mbedtls_rsa_context *rsa, const rs256_key_t *key, const uint8_t *digest,
                            const uint8_t *sig) {
    uint8_t exponent[RS256_EXPONENT_MAX_BYTES];
    size_t exponent_len = exponent_bytes(key->e, exponent);
    if (mbedtls_rsa_import_raw(rsa, key->n, key->n_len, NULL, 0, NULL, 0, NULL, 0, exponent, exponent_len) != 0 ||
        mbedtls_rsa_complete(rsa) != 0 || mbedtls_rsa_check_pubkey(rsa) != 0) {
        return RS256_E_KEY;
    }
    return verify_code(mbedtls_rsa_pkcs1_verify(rsa, MBEDTLS_MD_SHA256, RS256_DIGEST_BYTES, digest, sig));
}

static rs256_rc_t run_on_arena(const rs256_key_t *key, const uint8_t *digest, const uint8_t *sig) {
    mbedtls_rsa_context rsa;
    rs256_rc_t rc;
    if (mbedtls_platform_set_calloc_free(arena_calloc, arena_free) != 0) return RS256_E_CRYPTO;
    mbedtls_rsa_init(&rsa);
    rc = rsa_steps(&rsa, key, digest, sig);
    mbedtls_rsa_free(&rsa);
    return arena.refused ? RS256_E_MEMORY : rc;
}

static bool is_whole(const rs256_signed *given, const rs256_room *room) {
    if (given == NULL || given->sig == NULL || (given->msg == NULL && given->msg_len > 0)) return false;
    return room->work != NULL || room->cap == 0;
}

static rs256_rc_t precheck(const rs256_key_t *key, const rs256_signed *given, const rs256_room *room) {
    if (key == NULL || !is_whole(given, room)) return RS256_E_ARG;
    if (!rs256_key_ok(key)) return RS256_E_KEY;
    return given->sig_len == key->n_len ? RS256_OK : RS256_E_LENGTH;
}

rs256_rc_t rs256_verify(const rs256_key_t *key, const rs256_signed *given, rs256_room *room) {
    uint8_t digest[RS256_DIGEST_BYTES];
    rs256_rc_t rc;
    if (room == NULL) return RS256_E_ARG;
    room->used = 0;
    rc = precheck(key, given, room);
    if (rc != RS256_OK) return rc;
    if (mbedtls_sha256(given->msg, given->msg_len, digest, 0) != 0) return RS256_E_CRYPTO;
    arena_open(room);
    rc = run_on_arena(key, digest, given->sig);
    room->used = arena.used;
    memset(&arena, 0, sizeof arena);
    return rc;
}
