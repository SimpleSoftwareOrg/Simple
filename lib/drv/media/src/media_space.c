#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/media/src/media_internal.h"

enum { COPIES_WHILE_FINISHING = 2 };

static media_promise *promise_of(media_store *store, uint32_t upload) {
    for (uint32_t index = 0; index < MEDIA_OPENS_MAX; index++) {
        if (store->promised[index].upload == upload) return &store->promised[index];
    }
    return NULL;
}

static uint64_t promised_bytes(const media_store *store) {
    uint64_t total = 0;
    for (uint32_t index = 0; index < MEDIA_OPENS_MAX; index++) total += store->promised[index].bytes;
    return total;
}

bool media_promised(const media_store *store, media_part_id target, size_t len) {
    uint64_t end = (uint64_t)target.part * store->config.part_bytes + len;
    for (uint32_t index = 0; index < MEDIA_OPENS_MAX; index++) {
        if (store->promised[index].upload == target.upload) return end <= store->promised[index].bytes;
    }
    return false;
}

static media_outcome fits(const media_store *store, uint64_t wanted) {
    uint64_t cap = store->config.cap_bytes;
    if (store->used.bytes > cap || cap - store->used.bytes < wanted) return MEDIA_FULL;
    return media_room(store, COPIES_WHILE_FINISHING * wanted);
}

media_outcome media_admit(media_store *store, uint32_t upload, uint64_t bytes) {
    media_promise *slot;
    media_outcome fitting;
    if (store == NULL || !store->ready || upload == 0 || bytes == 0 || bytes > MEDIA_TOTAL_BYTES_MAX) return MEDIA_REFUSED;
    if (promise_of(store, upload) != NULL) return MEDIA_REFUSED;
    slot = promise_of(store, 0);
    if (slot == NULL) return MEDIA_BUSY;
    fitting = fits(store, promised_bytes(store) + bytes);
    if (fitting == MEDIA_OK) *slot = (media_promise){.bytes = bytes, .upload = upload};
    return fitting;
}

void media_release(media_store *store, uint32_t upload) {
    media_promise *slot = store == NULL || upload == 0 ? NULL : promise_of(store, upload);
    if (slot != NULL) *slot = (media_promise){.bytes = 0, .upload = 0};
}

static ports_kfs_err_t size_read(const media_store *store, core_str_t name, uint64_t *size) {
    ports_kfs_t files = store->config.files;
    size_t found = 0;
    ports_kfs_err_t probe = files.ops->read_all(files.ctx, name, NULL, 0, &found);
    *size = found;
    return probe == PORTS_KFS_E_TOO_BIG ? PORTS_KFS_OK : probe;
}

bool media_size(const media_store *store, core_str_t name, uint64_t *size) {
    return size_read(store, name, size) == PORTS_KFS_OK;
}

static void count_dropped(media_store *store, uint64_t size) {
    store->used.bytes -= size < store->used.bytes ? size : store->used.bytes;
    if (store->used.files > 0) store->used.files--;
}

media_outcome media_drop(media_store *store, const unsigned char *hash) {
    media_name name;
    core_str_t final_name;
    uint64_t size = 0;
    ports_kfs_err_t removed;
    ports_kfs_err_t probe;
    if (store == NULL || !store->ready || hash == NULL) return MEDIA_REFUSED;
    final_name = media_final_name(&name, hash);
    probe = size_read(store, final_name, &size);
    if (probe != PORTS_KFS_OK && probe != PORTS_KFS_E_NOT_FOUND) return MEDIA_DISK;
    removed = store->config.files.ops->remove(store->config.files.ctx, final_name);
    if (removed == PORTS_KFS_E_NOT_FOUND) return MEDIA_OK;
    if (removed != PORTS_KFS_OK) return MEDIA_DISK;
    count_dropped(store, size);
    return MEDIA_OK;
}
