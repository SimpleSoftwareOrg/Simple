#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/media/src/media_internal.h"

void media_reap_begin(media_reap *reap) {
    memset(reap, 0, sizeof *reap);
    reap->running = true;
}

static bool passed(media_reap *reap, const ports_kfs_dirent_t *entry) {
    if (entry->name_len > PORTS_KFS_NAME_MAX) return false;
    reap->from_len = entry->name_len;
    memcpy(reap->from, entry->name, entry->name_len);
    return true;
}

static media_outcome reap_page(media_store *store, media_reap *reap, const media_index *unwanted, uint32_t count) {
    uint32_t tried = 0;
    bool readable = true;
    media_outcome counted;
    for (uint32_t index = 0; index < count && readable && tried < MEDIA_REAP_DROPS; index++) {
        const ports_kfs_dirent_t *entry = &store->listing[index];
        unsigned char hash[MEDIA_HASH_BYTES];
        readable = passed(reap, entry);
        if (!readable || !media_final_hash(entry->name, entry->name_len, hash) || !unwanted->known(unwanted->context, hash)) continue;
        if (media_erase(store, hash) != MEDIA_OK) reap->missed++;
        tried++;
    }
    counted = media_sure(store);
    return readable ? counted : media_fail(store);
}

static media_outcome reap_next(media_store *store, media_reap *reap, const media_index *unwanted) {
    core_str_t from = {.ptr = reap->from, .len = reap->from_len};
    ports_kfs_t files = store->config.files;
    uint32_t count = 0;
    bool more = false;
    if (files.ops->list(files.ctx, from,
            (ports_kfs_page_t){store->listing, MEDIA_LISTING, &count, &more}) != PORTS_KFS_OK || count > MEDIA_LISTING) return media_fail(store);
    if (count == 0) {
        if (more) return media_fail(store);
        if (reap->from_len != 0) return media_sure(store);
        store->used = (media_usage){.bytes = 0, .files = 0};
        store->uncounted = false;
        return MEDIA_OK;
    }
    if (reap_page(store, reap, unwanted, count) != MEDIA_OK) return MEDIA_DISK;
    reap->running = true;
    return MEDIA_OK;
}

media_outcome media_reap_step(media_store *store, media_reap *reap, const media_index *unwanted) {
    bool running = reap->running;
    reap->running = false;
    if (store == NULL || !store->ready || unwanted == NULL || unwanted->known == NULL) return MEDIA_REFUSED;
    return running ? reap_next(store, reap, unwanted) : MEDIA_OK;
}
