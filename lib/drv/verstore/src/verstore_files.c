#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/verstore/src/verstore_parts.h"
#include "mbedtls/sha256.h"

enum { SHA256_NOT_224 = 0, PROGRAM_MODE = 0700 };

static verstore_state read_through(verstore *store, core_str_t name, mbedtls_sha256_context *whole, uint64_t *bytes) {
    const ports_kfs_t files = store->files;
    size_t count = sizeof store->work;
    while (count == sizeof store->work) {
        const ports_kfs_err_t said = files.ops->read_at(files.ctx, name, (ports_kfs_window_t){*bytes, store->work, sizeof store->work}, &count);
        if (said == PORTS_KFS_E_NOT_FOUND) return VERSTORE_MISSING;
        if (said != PORTS_KFS_OK) return VERSTORE_UNREAD;
        if (mbedtls_sha256_update(whole, (const unsigned char *)store->work, count) != 0) return VERSTORE_UNREAD;
        *bytes += count;
    }
    return VERSTORE_WHOLE;
}

void verstore_check(verstore *store, verstore_version *version) {
    char text[VERSTORE_HEX_BYTES];
    uint8_t found[SHA256_BYTES] = {0};
    mbedtls_sha256_context whole;
    version->bytes = 0;
    version->state = VERSTORE_UNREAD;
    mbedtls_sha256_init(&whole);
    if (mbedtls_sha256_starts(&whole, SHA256_NOT_224) == 0) {
        version->state = read_through(store, verstore_hex(text, version->digest), &whole, &version->bytes);
    }
    if (version->state == VERSTORE_WHOLE && mbedtls_sha256_finish(&whole, found) != 0) version->state = VERSTORE_UNREAD;
    if (version->state == VERSTORE_WHOLE && memcmp(found, version->digest, sizeof found) != 0) version->state = VERSTORE_DAMAGED;
    mbedtls_sha256_free(&whole);
}

verstore_state verstore_look(verstore *store, const uint8_t digest[SHA256_BYTES]) {
    verstore_version seen = {0};
    if (!store->ready) return VERSTORE_UNREAD;
    memcpy(seen.digest, digest, sizeof seen.digest);
    verstore_check(store, &seen);
    for (size_t index = 0; index < store->book.count; index++) {
        verstore_version *version = &store->book.versions[index];
        if (memcmp(version->digest, digest, SHA256_BYTES) != 0) continue;
        version->bytes = seen.bytes;
        version->state = seen.state;
    }
    return seen.state;
}

verstore_rc verstore_put(verstore *store, const uint8_t digest[SHA256_BYTES], core_str_t bytes) {
    const ports_kfs_t files = store->files;
    uint8_t found[SHA256_BYTES];
    char text[VERSTORE_HEX_BYTES];
    verstore_rc said;
    if (!store->ready) return VERSTORE_CLOSED;
    if (!sha256_of(bytes.ptr, bytes.len, found) || memcmp(found, digest, sizeof found) != 0) return VERSTORE_NOT_WHOLE;
    if (verstore_look(store, digest) == VERSTORE_WHOLE) return VERSTORE_OK;
    said = verstore_said(files.ops->replace(files.ctx, verstore_hex(text, digest), (ports_bytes_t){bytes.ptr, bytes.len}, PROGRAM_MODE));
    if (said != VERSTORE_OK) return said;
    return verstore_look(store, digest) == VERSTORE_WHOLE ? VERSTORE_OK : VERSTORE_NOT_WHOLE;
}

verstore_rc verstore_remove(verstore *store, const uint8_t digest[SHA256_BYTES]) {
    const ports_kfs_t files = store->files;
    char text[VERSTORE_HEX_BYTES];
    ports_kfs_err_t said;
    if (!store->ready) return VERSTORE_CLOSED;
    if (!verstore_book_stands(store)) return VERSTORE_FAILED;
    if (verstore_book_find(&store->next, digest) != NULL) return VERSTORE_NAMED;
    said = files.ops->remove(files.ctx, verstore_hex(text, digest));
    return said == PORTS_KFS_E_NOT_FOUND ? VERSTORE_ABSENT : verstore_said(said);
}

typedef struct verstore_rows {
    verstore_version *rows;
    size_t capacity;
    size_t count;
} verstore_rows;

static void add_row(verstore_rows *into, const verstore_version *row) {
    if (into->count < into->capacity) into->rows[into->count] = *row;
    into->count++;
}

static void add_loose(const verstore *store, verstore_rows *into, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        const ports_kfs_dirent_t *entry = &store->listing[index];
        verstore_version row = {.bytes = entry->size};
        if (!verstore_unhex(row.digest, (core_str_t){entry->name, entry->name_len})) continue;
        if (verstore_book_find(&store->book, row.digest) == NULL) add_row(into, &row);
    }
}

verstore_rc verstore_status(verstore *store, verstore_version *rows, size_t capacity, size_t *count) {
    const ports_kfs_t files = store->files;
    verstore_rows into = {rows, capacity, 0};
    ports_kfs_dirent_t last = {0};
    bool more = true;
    *count = 0;
    if (!store->ready) return VERSTORE_CLOSED;
    for (size_t index = 0; index < store->book.count; index++) add_row(&into, &store->book.versions[index]);
    while (more) {
        const core_str_t after = {last.name, last.name_len};
        uint32_t found = 0;
        if (files.ops->list(files.ctx, after, (ports_kfs_page_t){store->listing, VERSTORE_LISTING, &found, &more}) != PORTS_KFS_OK) return VERSTORE_FAILED;
        add_loose(store, &into, found);
        if (found > 0u) last = store->listing[found - 1u];
    }
    *count = into.count;
    return VERSTORE_OK;
}
