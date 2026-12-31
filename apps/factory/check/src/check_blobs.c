#include <string.h>

#include "apps/factory/check/check.h"
#include "lib/base/core/hex.h"
#include "lib/base/core/narrow.h"
#include "lib/fmt/sha256/sha256.h"

enum { NAME_BYTES = CORE_HEX_SIGNS_OF_BYTE * SHA256_BYTES };

static core_str_t name_of(const unsigned char *hash, char name[NAME_BYTES]) {
    core_hex_write(name, hash, SHA256_BYTES);
    return (core_str_t){name, NAME_BYTES};
}

static bool read_whole(const check_blobs *blobs, const unsigned char *hash, unsigned char *window, size_t *got) {
    char name[NAME_BYTES];
    uint8_t digest[SHA256_BYTES];
    const ports_kfs_t files = blobs->files;
    if (files.ops->read_all(files.ctx, name_of(hash, name), (ports_room_t){window, CHECK_BLOB_BYTES}, got) != PORTS_KFS_OK) return false;
    return sha256_of(window, *got, digest) && memcmp(digest, hash, sizeof digest) == 0;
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
    *bytes = core_at_most_u32(got, CHECK_BLOB_BYTES);
    return window;
}
