#include <string.h>

#include "lib/ds/treerows/src/treerows_internal.h"
#include "mbedtls/sha256.h"

enum { SHA256_NOT_224 = 0, SIZE_AT = 2, SIZE_BYTES = 8, CONTENT_AT = 10, HEAD_BYTES = 42, BITS = 8, BYTE_MASK = 0xFF };

static bool add_row(mbedtls_sha256_context *whole, const treerows_entry *entry) {
    unsigned char head[HEAD_BYTES] = {entry->row->mode, entry->row->path_length};
    for (uint32_t index = 0; index < SIZE_BYTES; index++) {
        head[SIZE_AT + index] = (entry->row->size >> (index * BITS)) & BYTE_MASK;
    }
    memcpy(head + CONTENT_AT, entry->row->content, sizeof entry->row->content);
    return mbedtls_sha256_update(whole, head, sizeof head) == 0 &&
           mbedtls_sha256_update(whole, (const unsigned char *)entry->name.ptr, entry->name.len) == 0;
}

static bool add_rows(mbedtls_sha256_context *whole, const treerows_view *view) {
    treerows_place place = {0};
    treerows_entry entry;
    while (treerows_take(view, &place, &entry)) {
        if (!add_row(whole, &entry)) return false;
    }
    return true;
}

bool treerows_digest(const treerows_view *view, uint8_t digest[TREEROWS_DIGEST_BYTES]) {
    mbedtls_sha256_context whole;
    bool made;
    mbedtls_sha256_init(&whole);
    made = mbedtls_sha256_starts(&whole, SHA256_NOT_224) == 0 && add_rows(&whole, view) &&
           mbedtls_sha256_finish(&whole, digest) == 0;
    mbedtls_sha256_free(&whole);
    return made;
}
