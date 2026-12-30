#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/blobcopy/src/blobcopy_internal.h"

enum {
    NIBBLE_BITS = 4,
    NIBBLE_MASK = 0x0F
};

static const char hex_digits[] = "0123456789abcdef";

static const unsigned char empty_digest[LISTFRAME_DIGEST_BYTES] = {
    0xE3, 0xB0, 0xC4, 0x42, 0x98, 0xFC, 0x1C, 0x14,
    0x9A, 0xFB, 0xF4, 0xC8, 0x99, 0x6F, 0xB9, 0x24,
    0x27, 0xAE, 0x41, 0xE4, 0x64, 0x9B, 0x93, 0x4C,
    0xA4, 0x95, 0x99, 0x1B, 0x78, 0x52, 0xB8, 0x55
};

core_str_t blobcopy_name(char name[BLOBCOPY_NAME_ROOM], const unsigned char digest[LISTFRAME_DIGEST_BYTES]) {
    for (uint32_t index = 0; index < LISTFRAME_DIGEST_BYTES; index++) {
        name[2u * index] = hex_digits[digest[index] >> NIBBLE_BITS];
        name[2u * index + 1u] = hex_digits[digest[index] & NIBBLE_MASK];
    }
    name[BLOBCOPY_NAME_BYTES] = '\0';
    return (core_str_t){name, BLOBCOPY_NAME_BYTES};
}

bool blobcopy_is_zero(const unsigned char digest[LISTFRAME_DIGEST_BYTES]) {
    for (uint32_t index = 0; index < LISTFRAME_DIGEST_BYTES; index++) {
        if (digest[index] != 0u) return false;
    }
    return true;
}

bool blobcopy_is_empty(const unsigned char digest[LISTFRAME_DIGEST_BYTES]) {
    return memcmp(digest, empty_digest, LISTFRAME_DIGEST_BYTES) == 0;
}

bool blobcopy_probe(ports_kfs_t store, const unsigned char digest[LISTFRAME_DIGEST_BYTES], bool *there, size_t *size) {
    char name[BLOBCOPY_NAME_ROOM];
    const core_str_t key = blobcopy_name(name, digest);
    size_t found = 0;
    const ports_kfs_err_t said = store.ops->read_all(store.ctx, key, NULL, 0u, &found);
    if (said == PORTS_KFS_E_NOT_FOUND) {
        *there = false;
        *size = 0u;
        return true;
    }
    if (said != PORTS_KFS_OK && said != PORTS_KFS_E_TOO_BIG) return false;
    *there = true;
    *size = found;
    return true;
}

bool blobcopy_there(const blobcopy *copy, uint16_t folder, const unsigned char digest[LISTFRAME_DIGEST_BYTES], bool *there) {
    size_t size = 0;
    return blobcopy_probe(copy->folders[folder], digest, there, &size);
}

static void sweep_page(blobcopy *copy, uint32_t count) {
    const ports_kfs_t parts = copy->config.parts;
    for (uint32_t index = 0; index < count; index++) {
        const ports_kfs_dirent_t *entry = &copy->listing[index];
        const core_str_t name = {entry->name, entry->name_len};
        if (blobcopy_file_needed(copy, entry->name, entry->name_len)) continue;
        (void)parts.ops->remove(parts.ctx, name);
    }
}

void blobcopy_sweep_parts(blobcopy *copy) {
    const ports_kfs_t parts = copy->config.parts;
    char after[BLOBCOPY_NAME_ROOM];
    uint32_t after_len = 0;
    bool more = true;
    while (more) {
        uint32_t count = 0;
        const core_str_t from = {after, after_len};
        if (parts.ops->list(parts.ctx, from, copy->listing, BLOBCOPY_LISTING, &count, &more) != PORTS_KFS_OK) return;
        if (count == 0u || count > BLOBCOPY_LISTING) return;
        after_len = copy->listing[count - 1u].name_len;
        if (after_len > BLOBCOPY_NAME_BYTES) return;
        memcpy(after, copy->listing[count - 1u].name, after_len);
        sweep_page(copy, count);
    }
}
