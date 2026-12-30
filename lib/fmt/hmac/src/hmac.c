/* HMAC-SHA256 over mbedTLS SHA-256 (RFC 2104). No allocation, no mutable static data; every context is on the stack. */
#include "lib/fmt/hmac/hmac.h"

#include <string.h>

#include "mbedtls/platform_util.h"
#include "mbedtls/sha256.h"

enum {
    SHA256_BLOCK_BYTES = 64,
    SHA256_DIGEST_BYTES = 32,
    INNER_PAD_BYTE = 0x36,
    OUTER_PAD_BYTE = 0x5C,
    HEX_DIGITS_PER_BYTE = 2,
    HEX_BASE = 16,
    HEX_LETTER_VALUE_FIRST = 10,
    DIGEST_HEX_LENGTH = HEX_DIGITS_PER_BYTE * SHA256_DIGEST_BYTES
};

typedef struct sha256_pair {
    const uint8_t *first;
    size_t first_len;
    const uint8_t *second;
    size_t second_len;
} sha256_pair;

typedef struct hmac_work {
    uint8_t k0[SHA256_BLOCK_BYTES];
    uint8_t pad[SHA256_BLOCK_BYTES];
    uint8_t inner[SHA256_DIGEST_BYTES];
} hmac_work;

static bool sha256_cat(sha256_pair pair, uint8_t out[SHA256_DIGEST_BYTES]) {
    mbedtls_sha256_context ctx;
    mbedtls_sha256_init(&ctx);
    int rc = mbedtls_sha256_starts(&ctx, 0);
    if (rc == 0) {
        rc = mbedtls_sha256_update(&ctx, pair.first, pair.first_len);
    }
    if (rc == 0) {
        rc = mbedtls_sha256_update(&ctx, pair.second, pair.second_len);
    }
    if (rc == 0) {
        rc = mbedtls_sha256_finish(&ctx, out);
    }
    mbedtls_sha256_free(&ctx);
    return rc == 0;
}

static bool key_block(const uint8_t *key, size_t kl, uint8_t k0[SHA256_BLOCK_BYTES]) {
    if (kl > SHA256_BLOCK_BYTES) {
        return mbedtls_sha256(key, kl, k0, 0) == 0;
    }
    for (size_t i = 0; i < kl; i++) {
        k0[i] = key[i];
    }
    return true;
}

static void xor_pad(const uint8_t k0[SHA256_BLOCK_BYTES], uint8_t v, uint8_t pad[SHA256_BLOCK_BYTES]) {
    for (size_t i = 0; i < SHA256_BLOCK_BYTES; i++) {
        pad[i] = k0[i] ^ v;
    }
}

static void hmac_wipe(hmac_work *work) {
    mbedtls_platform_zeroize(work->k0, sizeof work->k0);
    mbedtls_platform_zeroize(work->pad, sizeof work->pad);
    mbedtls_platform_zeroize(work->inner, sizeof work->inner);
}

static bool hmac_digest_pads(hmac_work *work, const uint8_t *msg, size_t ml, uint8_t out[SHA256_DIGEST_BYTES]) {
    xor_pad(work->k0, INNER_PAD_BYTE, work->pad);
    if (!sha256_cat((sha256_pair){work->pad, sizeof work->pad, msg, ml}, work->inner)) {
        return false;
    }
    xor_pad(work->k0, OUTER_PAD_BYTE, work->pad);
    return sha256_cat((sha256_pair){work->pad, sizeof work->pad, work->inner, sizeof work->inner}, out);
}

bool hmac_sha256(const uint8_t *key, size_t kl, const uint8_t *msg, size_t ml, uint8_t out[SHA256_DIGEST_BYTES]) {
    if (out == NULL || (key == NULL && kl > 0) || (msg == NULL && ml > 0)) {
        return false;
    }
    hmac_work work;
    memset(work.k0, 0, sizeof work.k0);
    bool ok = key_block(key, kl, work.k0);
    if (ok) {
        ok = hmac_digest_pads(&work, msg, ml, out);
    }
    hmac_wipe(&work);
    return ok;
}

bool hmac_sha256_verify(const uint8_t *key, size_t kl, const uint8_t *msg, size_t ml, const uint8_t *tag, size_t tl) {
    uint8_t mac[SHA256_DIGEST_BYTES];
    bool ok = tag != NULL && tl == SHA256_DIGEST_BYTES && hmac_sha256(key, kl, msg, ml, mac);
    uint8_t diff = 0;
    for (size_t i = 0; ok && i < SHA256_DIGEST_BYTES; i++) {
        diff |= (mac[i] ^ tag[i]);
    }
    mbedtls_platform_zeroize(mac, sizeof mac);
    return ok && diff == 0;
}

/* The value of one hex digit, or -1 when c is not one. */
static int nibble(unsigned char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + HEX_LETTER_VALUE_FIRST;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + HEX_LETTER_VALUE_FIRST;
    }
    return -1;
}

static bool hmac_hex_byte(const char *pair, uint8_t *out) {
    int hi = nibble((unsigned char)pair[0]);
    int lo = nibble((unsigned char)pair[1]);
    int value = hi * HEX_BASE + lo;
    if (hi < 0 || lo < 0 || value < 0 || value > UINT8_MAX) return false;
    *out = value & UINT8_MAX;
    return true;
}

bool hmac_hex_decode(const char *hex, size_t n, uint8_t out[SHA256_DIGEST_BYTES]) {
    uint8_t bytes[SHA256_DIGEST_BYTES];
    if (hex == NULL || out == NULL || n != DIGEST_HEX_LENGTH) return false;
    for (size_t i = 0; i < SHA256_DIGEST_BYTES; i++) {
        if (!hmac_hex_byte(hex + HEX_DIGITS_PER_BYTE * i, &bytes[i])) {
            mbedtls_platform_zeroize(bytes, sizeof bytes);
            return false;
        }
    }
    memcpy(out, bytes, sizeof bytes);
    mbedtls_platform_zeroize(bytes, sizeof bytes);
    return true;
}
