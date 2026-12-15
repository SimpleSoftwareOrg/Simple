#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/media/src/media_internal.h"

enum { SHA256_NOT_224 = 0 };

static bool size_fits(const media_finish *finish, uint32_t part, size_t size) {
    size_t part_bytes = finish->store->config.part_bytes;
    if (part + 1u < finish->count) return size == part_bytes;
    return size >= 1u && size <= part_bytes;
}

static media_outcome part_present(media_finish *finish, uint32_t part) {
    ports_kfs_t files = finish->store->config.files;
    media_name name;
    size_t size = 0;
    ports_kfs_err_t probe = files.ops->read_all(files.ctx, media_staging_name(&name, finish->upload, part), NULL, 0, &size);
    if (probe == PORTS_KFS_E_NOT_FOUND) return MEDIA_INCOMPLETE;
    if (probe != PORTS_KFS_OK && probe != PORTS_KFS_E_TOO_BIG) return MEDIA_DISK;
    if (!size_fits(finish, part, size)) return MEDIA_INCOMPLETE;
    finish->total += size;
    return MEDIA_OK;
}

static size_t size_of_part(const media_finish *finish, uint32_t part) {
    size_t part_bytes = finish->store->config.part_bytes;
    if (part + 1u < finish->count) return part_bytes;
    return finish->total - (finish->count - 1u) * part_bytes;
}

static media_outcome part_kept(media_finish *finish, uint32_t part) {
    media_store *store = finish->store;
    ports_kfs_t files = store->config.files;
    unsigned char *hash = finish->stored->parts[part];
    media_name name;
    size_t got = 0;
    core_str_t staging = media_staging_name(&name, finish->upload, part);
    ports_kfs_err_t read = files.ops->read_all(files.ctx, staging, store->work.bytes, store->config.part_bytes, &got);
    if (read == PORTS_KFS_E_NOT_FOUND || read == PORTS_KFS_E_TOO_BIG) return MEDIA_INCOMPLETE;
    if (read != PORTS_KFS_OK) return MEDIA_DISK;
    if (got != size_of_part(finish, part)) return MEDIA_INCOMPLETE;
    if (!media_hash(store->work.bytes, got, hash)) return MEDIA_DISK;
    if (mbedtls_sha256_update(&finish->whole, store->work.bytes, got) != 0) return MEDIA_DISK;
    if (part == 0) finish->stored->type = media_sniff(store->work.bytes, got);
    return media_keep(store, store->work.bytes, got, hash);
}

static media_outcome parts_kept(media_finish *finish) {
    media_outcome outcome = MEDIA_OK;
    for (uint32_t part = 0; part < finish->count && outcome == MEDIA_OK; part++) outcome = part_present(finish, part);
    if (outcome != MEDIA_OK) return outcome;
    if (mbedtls_sha256_starts(&finish->whole, SHA256_NOT_224) != 0) return MEDIA_DISK;
    for (uint32_t part = 0; part < finish->count && outcome == MEDIA_OK; part++) outcome = part_kept(finish, part);
    if (outcome != MEDIA_OK) return outcome;
    if (mbedtls_sha256_finish(&finish->whole, finish->stored->whole) != 0) return MEDIA_DISK;
    return MEDIA_OK;
}

static bool staging_removed(const media_finish *finish) {
    ports_kfs_t files = finish->store->config.files;
    bool removed = true;
    for (uint32_t part = 0; part < finish->count; part++) {
        media_name name;
        ports_kfs_err_t gone = files.ops->remove(files.ctx, media_staging_name(&name, finish->upload, part));
        if (gone != PORTS_KFS_OK && gone != PORTS_KFS_E_NOT_FOUND) removed = false;
    }
    return removed;
}

media_outcome media_done(media_store *store, uint32_t upload, uint32_t part_count, media_stored *stored) {
    media_finish finish = {.store = store, .stored = stored, .upload = upload, .count = part_count, .total = 0};
    media_outcome outcome;
    if (stored != NULL) memset(stored, 0, sizeof *stored);
    if (store == NULL || !store->ready || stored == NULL || upload == 0) return MEDIA_REFUSED;
    if (part_count == 0 || part_count > MEDIA_PARTS_MAX) return MEDIA_REFUSED;
    mbedtls_sha256_init(&finish.whole);
    outcome = parts_kept(&finish);
    mbedtls_sha256_free(&finish.whole);
    if (outcome != MEDIA_OK) {
        memset(stored, 0, sizeof *stored);
        return outcome;
    }
    media_release(store, upload);
    stored->bytes = finish.total;
    stored->part_count = part_count;
    stored->staging_left = !staging_removed(&finish);
    return MEDIA_OK;
}
