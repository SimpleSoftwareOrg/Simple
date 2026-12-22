#include <string.h>

#include "lib/fmt/keybook/src/keybook_internal.h"
#include "mbedtls/sha256.h"

enum {
    KEYBOOK_BLOCK_BYTES = 64,
    KEYBOOK_DIGEST_BYTES = 32,
    KEYBOOK_INNER_PAD = 0x36,
    KEYBOOK_OUTER_PAD = 0x5C,
    KEYBOOK_NOT_224 = 0
};

typedef struct keybook_part {
    const void *bytes;
    size_t len;
} keybook_part;

static bool keybook_feed(mbedtls_sha256_context *context, const keybook_part *parts, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (mbedtls_sha256_update(context, parts[index].bytes, parts[index].len) != 0) {
            return false;
        }
    }
    return true;
}

static bool keybook_digest(const keybook_part *parts, size_t count, uint8_t out[KEYBOOK_DIGEST_BYTES]) {
    mbedtls_sha256_context context;
    mbedtls_sha256_init(&context);
    bool made = mbedtls_sha256_starts(&context, KEYBOOK_NOT_224) == 0 && keybook_feed(&context, parts, count) &&
                mbedtls_sha256_finish(&context, out) == 0;
    mbedtls_sha256_free(&context);
    return made;
}

static void keybook_pad(const keybook *book, uint8_t mask, uint8_t out[KEYBOOK_BLOCK_BYTES]) {
    for (size_t index = 0; index < KEYBOOK_BLOCK_BYTES; index++) {
        uint8_t key = index < KEYBOOK_SALT_BYTES ? book->salt[index] : 0u;
        out[index] = (key ^ mask) & UINT8_MAX;
    }
}

static bool keybook_inner(const keybook *book, const keybook_row *row, uint8_t out[KEYBOOK_DIGEST_BYTES]) {
    static const uint8_t divider = 0;
    uint8_t pad[KEYBOOK_BLOCK_BYTES];
    keybook_pad(book, KEYBOOK_INNER_PAD, pad);
    const keybook_part parts[] = {
        {pad, sizeof pad}, {row->name, row->name_len}, {&divider, sizeof divider}, {row->current.bytes, row->current.stamp.len}};
    bool made = keybook_digest(parts, sizeof parts / sizeof parts[0], out);
    keybook_wipe_bytes(pad, sizeof pad);
    return made;
}

static bool keybook_outer(const keybook *book, const uint8_t inner[KEYBOOK_DIGEST_BYTES], uint8_t out[KEYBOOK_DIGEST_BYTES]) {
    uint8_t pad[KEYBOOK_BLOCK_BYTES];
    keybook_pad(book, KEYBOOK_OUTER_PAD, pad);
    const keybook_part parts[] = {{pad, sizeof pad}, {inner, KEYBOOK_DIGEST_BYTES}};
    bool made = keybook_digest(parts, sizeof parts / sizeof parts[0], out);
    keybook_wipe_bytes(pad, sizeof pad);
    return made;
}

bool keybook_fingerprint(const keybook *book, const keybook_row *row, uint8_t out[KEYBOOK_FINGERPRINT_BYTES]) {
    uint8_t inner[KEYBOOK_DIGEST_BYTES];
    uint8_t mac[KEYBOOK_DIGEST_BYTES];
    bool made = keybook_inner(book, row, inner) && keybook_outer(book, inner, mac);
    if (made) {
        memcpy(out, mac, KEYBOOK_FINGERPRINT_BYTES);
    }
    keybook_wipe_bytes(inner, sizeof inner);
    keybook_wipe_bytes(mac, sizeof mac);
    return made;
}
