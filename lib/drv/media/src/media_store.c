#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/media/src/media_internal.h"

static bool files_valid(ports_kfs_t files) {
    const ports_kfs_ops_t *ops = files.ops;
    if (ops == NULL || ops->read_all == NULL || ops->read_at == NULL || ops->replace == NULL) return false;
    return ops->list != NULL && ops->remove != NULL && ops->free_bytes != NULL;
}

bool media_store_init(media_store *store, const media_store_config *config) {
    if (store == NULL) return false;
    store->ready = false;
    if (config == NULL || !files_valid(config->files)) return false;
    if (config->cap_bytes == 0) return false;
    if (config->part_bytes == 0 || config->part_bytes > MEDIA_PART_BYTES_MAX) return false;
    store->config = *config;
    store->used = (media_usage){.bytes = 0, .files = 0};
    memset(store->promised, 0, sizeof store->promised);
    store->ready = media_count(store) == MEDIA_OK;
    return store->ready;
}

media_outcome media_written(ports_kfs_err_t written) {
    if (written == PORTS_KFS_OK) return MEDIA_OK;
    if (written == PORTS_KFS_E_NO_SPACE) return MEDIA_NO_ROOM;
    return MEDIA_DISK;
}

media_outcome media_room(const media_store *store, size_t len) {
    ports_kfs_t files = store->config.files;
    uint64_t free_bytes = 0;
    if (files.ops->free_bytes(files.ctx, &free_bytes) != PORTS_KFS_OK) return MEDIA_DISK;
    if (free_bytes < store->config.reserve_bytes || free_bytes - store->config.reserve_bytes < len) return MEDIA_NO_ROOM;
    return MEDIA_OK;
}

media_outcome media_part_write(media_store *store, media_part_id target, const unsigned char *body, size_t len) {
    media_name name;
    media_outcome room;
    ports_kfs_t files;
    if (store == NULL || !store->ready || body == NULL || target.upload == 0 || target.part >= MEDIA_PARTS_MAX) return MEDIA_REFUSED;
    if (len == 0 || len > store->config.part_bytes || !media_promised(store, target, len)) return MEDIA_REFUSED;
    room = media_room(store, len);
    if (room != MEDIA_OK) return room;
    files = store->config.files;
    return media_written(files.ops->replace(files.ctx, media_staging_name(&name, target.upload, target.part), body, len, MEDIA_FILE_MODE));
}

static bool same_bytes(media_store *store, core_str_t name, const unsigned char *bytes, size_t len) {
    ports_kfs_t files = store->config.files;
    size_t offset = 0;
    while (offset < len) {
        size_t got = 0;
        size_t want = len - offset < MEDIA_CHUNK_BYTES ? len - offset : MEDIA_CHUNK_BYTES;
        if (files.ops->read_at(files.ctx, name, offset, store->chunk, want, &got) != PORTS_KFS_OK) return false;
        if (got != want || memcmp(store->chunk, bytes + offset, want) != 0) return false;
        offset += want;
    }
    return true;
}

static void count_kept(media_store *store, bool found, uint64_t grown) {
    store->used.bytes += grown;
    if (!found) store->used.files++;
}

media_outcome media_keep(media_store *store, const unsigned char *bytes, size_t len, const unsigned char *hash) {
    media_name name;
    core_str_t final_name = media_final_name(&name, hash);
    ports_kfs_t files = store->config.files;
    media_outcome outcome;
    uint64_t size = 0;
    bool found = media_size(store, final_name, &size);
    if (found && size == len && same_bytes(store, final_name, bytes, len)) return MEDIA_OK;
    outcome = media_room(store, len);
    if (outcome != MEDIA_OK) return outcome;
    outcome = media_written(files.ops->replace(files.ctx, final_name, bytes, len, MEDIA_FILE_MODE));
    if (outcome == MEDIA_OK) count_kept(store, found, len - size);
    return outcome;
}

static bool read_arguments_ok(const media_store *store, const unsigned char *hash, const media_window *window) {
    return store != NULL && store->ready && hash != NULL && window != NULL;
}

bool media_part_read(const media_store *store, const unsigned char *hash, media_window *window, size_t *bytes) {
    unsigned char digest[MEDIA_HASH_BYTES];
    media_name name;
    size_t got = 0;
    ports_kfs_t files;
    if (bytes == NULL) return false;
    *bytes = 0;
    if (!read_arguments_ok(store, hash, window)) return false;
    files = store->config.files;
    if (files.ops->read_all(files.ctx, media_final_name(&name, hash), window->bytes, sizeof window->bytes, &got) != PORTS_KFS_OK) {
        return false;
    }
    if (got > sizeof window->bytes || !media_hash(window->bytes, got, digest)) return false;
    if (memcmp(digest, hash, MEDIA_HASH_BYTES) != 0) return false;
    *bytes = got;
    return true;
}
