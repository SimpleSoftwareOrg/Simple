#include <string.h>

#include "apps/factory/check/check.h"
#include "lib/fmt/sha256/sha256.h"

enum { NAME_BYTES = 2 * SHA256_BYTES, HIGH_SHIFT = 4, LOW_BITS = 15 };

static core_str_t name_of(const unsigned char *hash, char name[NAME_BYTES]) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < SHA256_BYTES; index++) {
        name[2 * index] = digits[hash[index] >> HIGH_SHIFT];
        name[2 * index + 1] = digits[hash[index] & LOW_BITS];
    }
    return (core_str_t){name, NAME_BYTES};
}

static bool read_whole(const check_blobs *blobs, const unsigned char *hash, unsigned char *window, size_t *got) {
    char name[NAME_BYTES];
    uint8_t digest[SHA256_BYTES];
    const ports_kfs_t files = blobs->files;
    if (files.ops->read_all(files.ctx, name_of(hash, name), window, CHECK_BLOB_BYTES, got) != PORTS_KFS_OK) return false;
    return sha256_of(window, *got, digest) && memcmp(digest, hash, sizeof digest) == 0;
}

static uint32_t length_of(size_t got) {
    uint32_t length = 0;
    for (uint32_t bit = CHECK_BLOB_BYTES; bit > 0; bit /= 2u) {
        if (got - length >= bit) length += bit;
    }
    return length;
}

const unsigned char *check_blob(void *context, const unsigned char *hash, uint32_t *bytes) {
    check_blobs *blobs = context;
    unsigned char *window = blobs->content[blobs->next];
    size_t got = 0;
    *bytes = 0;
    blobs->next = (blobs->next + 1u) % CHECK_BLOB_WINDOWS;
    if (!read_whole(blobs, hash, window, &got) || got > CHECK_BLOB_BYTES) {
        blobs->missing++;
        return NULL;
    }
    *bytes = length_of(got);
    return window;
}
