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

static media_outcome fits(media_store *store, uint64_t wanted) {
    uint64_t cap = store->config.cap_bytes;
    media_outcome sure = media_sure(store);
    if (sure != MEDIA_OK) return sure;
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

media_probe media_size(const media_store *store, core_str_t name, uint64_t *size) {
    ports_kfs_t files = store->config.files;
    size_t found = 0;
    ports_kfs_err_t probe = files.ops->read_all(files.ctx, name, (ports_room_t){NULL, 0}, &found);
    *size = 0;
    if (probe == PORTS_KFS_E_NOT_FOUND) return MEDIA_PROBE_MISSING;
    if (probe != PORTS_KFS_OK && probe != PORTS_KFS_E_TOO_BIG) return MEDIA_PROBE_FAILED;
    *size = found;
    return MEDIA_PROBE_FOUND;
}

media_outcome media_sure(media_store *store) {
    if (store == NULL || !store->ready) return MEDIA_REFUSED;
    return store->uncounted ? media_count(store) : MEDIA_OK;
}

static media_outcome erased_account(media_store *store, media_probe probe, uint64_t size) {
    if (probe != MEDIA_PROBE_FOUND || store->uncounted || size > store->used.bytes || store->used.files == 0) {
        store->uncounted = true;
        return MEDIA_OK;
    }
    store->used.bytes -= size;
    store->used.files--;
    return MEDIA_OK;
}

media_outcome media_erase(media_store *store, const unsigned char *hash) {
    media_name name;
    core_str_t final_name;
    uint64_t size = 0;
    media_probe probe;
    ports_kfs_err_t removed;
    if (store == NULL || !store->ready || hash == NULL) return MEDIA_REFUSED;
    final_name = media_final_name(&name, hash);
    probe = media_size(store, final_name, &size);
    removed = store->config.files.ops->remove(store->config.files.ctx, final_name);
    if (removed == PORTS_KFS_E_NOT_FOUND) {
        if (probe != MEDIA_PROBE_MISSING) store->uncounted = true;
        return MEDIA_OK;
    }
    if (removed != PORTS_KFS_OK) return media_fail(store);
    return erased_account(store, probe, size);
}

media_outcome media_drop(media_store *store, const unsigned char *hash) {
    media_outcome removed = media_erase(store, hash);
    if (removed == MEDIA_REFUSED) return MEDIA_REFUSED;
    if (media_sure(store) != MEDIA_OK) store->uncounted = true;
    return removed;
}
