#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/media/src/media_internal.h"
#include "mbedtls/sha256.h"

enum { SHA256_NOT_224 = 0 };

_Static_assert(sizeof(mbedtls_sha256_context) <= MEDIA_HASH_STATE_BYTES, "a running hash fits media_finish");

static bool size_fits(const media_store *store, const media_finish *finish, uint32_t part, size_t size) {
    size_t part_bytes = store->config.part_bytes;
    if (part + 1u < finish->count) return size == part_bytes;
    return size >= 1u && size <= part_bytes;
}

static media_outcome part_present(media_store *store, media_finish *finish, uint32_t part) {
    media_name name;
    uint64_t size = 0;
    media_probe probe = media_size(store, media_staging_name(&name, finish->upload, part), &size);
    if (probe == MEDIA_PROBE_MISSING) return MEDIA_INCOMPLETE;
    if (probe == MEDIA_PROBE_FAILED) return media_fail(store);
    if (!size_fits(store, finish, part, size)) return MEDIA_INCOMPLETE;
    finish->total += size;
    return MEDIA_OK;
}

static size_t size_of_part(const media_store *store, const media_finish *finish, uint32_t part) {
    size_t part_bytes = store->config.part_bytes;
    if (part + 1u < finish->count) return part_bytes;
    return finish->total - (finish->count - 1u) * part_bytes;
}

static bool hash_begin(media_finish *finish) {
    mbedtls_sha256_context whole;
    mbedtls_sha256_init(&whole);
    if (mbedtls_sha256_starts(&whole, SHA256_NOT_224) != 0) return false;
    memcpy(finish->hashing, &whole, sizeof whole);
    return true;
}

static bool hash_add(media_finish *finish, const unsigned char *bytes, size_t len) {
    mbedtls_sha256_context whole;
    memcpy(&whole, finish->hashing, sizeof whole);
    if (mbedtls_sha256_update(&whole, bytes, len) != 0) return false;
    memcpy(finish->hashing, &whole, sizeof whole);
    return true;
}

static bool hash_end(const media_finish *finish, unsigned char *hash) {
    mbedtls_sha256_context whole;
    memcpy(&whole, finish->hashing, sizeof whole);
    return mbedtls_sha256_finish(&whole, hash) == 0;
}

static media_outcome part_read(media_store *store, const media_finish *finish, uint32_t part, size_t *got) {
    ports_kfs_t files = store->config.files;
    media_name name;
    core_str_t staging = media_staging_name(&name, finish->upload, part);
    ports_kfs_err_t read = files.ops->read_all(files.ctx, staging, (ports_room_t){store->work.bytes, store->config.part_bytes}, got);
    if (read == PORTS_KFS_E_NOT_FOUND || read == PORTS_KFS_E_TOO_BIG) return MEDIA_INCOMPLETE;
    if (read != PORTS_KFS_OK) return media_fail(store);
    return *got == size_of_part(store, finish, part) ? MEDIA_OK : MEDIA_INCOMPLETE;
}

static media_outcome parts_kept(media_store *store, const media_finish *finish, media_stored *stored) {
    if (!hash_end(finish, stored->whole)) return MEDIA_DISK;
    media_release(store, finish->upload);
    stored->bytes = finish->total;
    stored->part_count = finish->count;
    return MEDIA_OK;
}

static media_outcome keep_part_bytes(media_store *store, media_finish *finish, media_stored *stored, size_t got) {
    uint32_t part = finish->stored;
    media_piece piece = {.bytes = store->work.bytes, .len = got, .added = false};
    media_outcome outcome = media_keep(store, &piece, stored->parts[part]);
    if (piece.added) stored->added |= UINT64_C(1) << part;
    if (outcome == MEDIA_OK || piece.added) finish->stored++;
    return outcome;
}

static media_outcome part_kept(media_store *store, media_finish *finish, media_stored *stored) {
    uint32_t part = finish->stored;
    size_t got = 0;
    media_outcome outcome = part_read(store, finish, part, &got);
    if (outcome != MEDIA_OK) return outcome;
    if (!media_hash(store->work.bytes, got, stored->parts[part]) || !hash_add(finish, store->work.bytes, got)) return MEDIA_DISK;
    if (part == 0) stored->type = media_sniff(store->work.bytes, got);
    outcome = keep_part_bytes(store, finish, stored, got);
    if (outcome != MEDIA_OK) return outcome;
    return finish->stored < finish->count ? MEDIA_OK : parts_kept(store, finish, stored);
}

static void staging_removed(media_store *store, media_finish *finish, media_stored *stored) {
    ports_kfs_t files = store->config.files;
    media_name name;
    ports_kfs_err_t gone = files.ops->remove(files.ctx, media_staging_name(&name, finish->upload, finish->removed));
    if (gone != PORTS_KFS_OK && gone != PORTS_KFS_E_NOT_FOUND) {
        store->uncounted = true;
        stored->staging_left = true;
    }
    finish->removed++;
}

media_outcome media_finish_begin(media_store *store, media_finish *finish, media_stored *stored) {
    media_outcome outcome;
    memset(stored, 0, sizeof *stored);
    if (store == NULL || !store->ready || finish->upload == 0) return MEDIA_REFUSED;
    if (finish->count == 0 || finish->count > MEDIA_PARTS_MAX) return MEDIA_REFUSED;
    outcome = media_sure(store);
    finish->total = 0;
    finish->stored = 0;
    finish->removed = 0;
    for (uint32_t part = 0; part < finish->count && outcome == MEDIA_OK; part++) outcome = part_present(store, finish, part);
    if (outcome != MEDIA_OK) return outcome;
    return hash_begin(finish) ? MEDIA_OK : MEDIA_DISK;
}

bool media_finish_ended(const media_finish *finish) {
    return finish->stored == finish->count && finish->removed == finish->count;
}

media_outcome media_finish_step(media_store *store, media_finish *finish, media_stored *stored) {
    if (media_finish_ended(finish)) return MEDIA_OK;
    if (finish->stored == finish->count) {
        staging_removed(store, finish, stored);
        return MEDIA_OK;
    }
    return part_kept(store, finish, stored);
}

media_outcome media_done(media_store *store, uint32_t upload, uint32_t part_count, media_stored *stored) {
    media_finish finish = {.upload = upload, .count = part_count};
    media_outcome outcome;
    if (stored == NULL) return MEDIA_REFUSED;
    outcome = media_finish_begin(store, &finish, stored);
    while (outcome == MEDIA_OK && !media_finish_ended(&finish)) outcome = media_finish_step(store, &finish, stored);
    if (outcome != MEDIA_OK) memset(stored, 0, sizeof *stored);
    return outcome;
}
