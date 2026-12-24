#include <string.h>

#include "mbedtls/ecdsa.h"
#include "mbedtls/ecp.h"
#include "mbedtls/platform.h"

#include "lib/sim/passkeysim/src/passkeysim_internal.h"

enum { ARENA_BYTES = 262144, ARENA_ALIGN = 16 };

static _Alignas(ARENA_ALIGN) uint8_t arena[ARENA_BYTES];
static size_t arena_used = ARENA_BYTES;

static void *arena_calloc(size_t count, size_t size) {
    size_t bytes;
    uint8_t *block = arena + arena_used;
    if (__builtin_mul_overflow(count, size, &bytes) || bytes > ARENA_BYTES - arena_used) {
        return NULL;
    }
    arena_used += (bytes + ARENA_ALIGN - 1) / ARENA_ALIGN * ARENA_ALIGN;
    return memset(block, 0, bytes);
}

static void arena_free(void *payload) {
    (void)payload;
}

static bool arena_open(mbedtls_ecp_keypair *pair) {
    arena_used = 0;
    mbedtls_ecp_keypair_init(pair);
    return mbedtls_platform_set_calloc_free(arena_calloc, arena_free) == 0;
}

static void arena_close(mbedtls_ecp_keypair *pair) {
    mbedtls_ecp_keypair_free(pair);
    arena_used = ARENA_BYTES;
}

static int random_fill(void *random, unsigned char *bytes, size_t size) {
    ports_random_t port = simrng_port(random);
    return port.ops->fill(port.ctx, bytes, size) == PORTS_RANDOM_OK ? 0 : MBEDTLS_ERR_ECP_RANDOM_FAILED;
}

static bool public_write(const mbedtls_ecp_keypair *pair, passkeysim_public *made) {
    uint8_t point[1 + sizeof *made];
    size_t size = 0;
    if (mbedtls_ecp_write_public_key(pair, MBEDTLS_ECP_PF_UNCOMPRESSED, &size, point, sizeof point) != 0 ||
        size != sizeof point) {
        return false;
    }
    memcpy(made->x, point + 1, sizeof made->x);
    memcpy(made->y, point + 1 + sizeof made->x, sizeof made->y);
    return true;
}

bool passkeysim_curve_make(passkeysim_call *call) {
    mbedtls_ecp_keypair pair;
    size_t size = 0;
    bool good = arena_open(&pair) &&
                mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1, &pair, random_fill, &call->random) == 0 &&
                mbedtls_ecp_write_key_ext(&pair, &size, call->key.secret, sizeof call->key.secret) == 0 &&
                size == sizeof call->key.secret && public_write(&pair, &call->made);
    arena_close(&pair);
    return good;
}

bool passkeysim_curve_sign(passkeysim_call *call) {
    passkeysim_answer *answer = call->answer;
    const uint8_t *secret = call->key.secret;
    mbedtls_ecp_keypair pair;
    bool good = arena_open(&pair) &&
                mbedtls_ecp_read_key(MBEDTLS_ECP_DP_SECP256R1, &pair, secret, PASSKEYSIM_SECRET_BYTES) == 0 &&
                mbedtls_ecdsa_write_signature(&pair, MBEDTLS_MD_SHA256, call->digest, sizeof call->digest,
                                              answer->signature, sizeof answer->signature, &answer->signature_size,
                                              random_fill, &call->random) == 0;
    arena_close(&pair);
    return good;
}
