#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/media/src/media_internal.h"

typedef struct media_open_set {
    media_store *store;
    const uint32_t *open;
    uint32_t count;
} media_open_set;

static const char SWEEP_FROM[] = "part";
static const char STAGING_PREFIX[] = "part-";

static bool past_staging(const ports_kfs_dirent_t *entry) {
    size_t compared = entry->name_len < MEDIA_STAGING_PREFIX_BYTES ? entry->name_len : MEDIA_STAGING_PREFIX_BYTES;
    return memcmp(entry->name, STAGING_PREFIX, compared) > 0;
}

static bool is_open(const media_open_set *set, uint32_t upload) {
    for (uint32_t index = 0; index < set->count; index++) {
        if (set->open[index] == upload) return true;
    }
    return false;
}

static bool still_open(const media_open_set *set, const ports_kfs_dirent_t *entry) {
    uint32_t upload = 0;
    return media_staging_upload(entry->name, entry->name_len, &upload) && is_open(set, upload);
}

static media_page sweep_entry(void *context, const ports_kfs_dirent_t *entry) {
    const media_open_set *set = context;
    ports_kfs_t files = set->store->config.files;
    ports_kfs_err_t removed;
    if (past_staging(entry)) return MEDIA_PAGE_DONE;
    if (!media_is_staging(entry->name, entry->name_len) || still_open(set, entry)) return MEDIA_PAGE_MORE;
    removed = files.ops->remove(files.ctx, (core_str_t){.ptr = entry->name, .len = entry->name_len});
    return removed == PORTS_KFS_OK || removed == PORTS_KFS_E_NOT_FOUND ? MEDIA_PAGE_MORE : MEDIA_PAGE_FAILED;
}

static void release_closed(media_store *store, const media_open_set *set) {
    for (uint32_t index = 0; index < MEDIA_OPENS_MAX; index++) {
        uint32_t upload = store->promised[index].upload;
        if (upload != 0 && !is_open(set, upload)) media_release(store, upload);
    }
}

media_outcome media_sweep(media_store *store, const uint32_t *open, uint32_t open_count) {
    media_open_set set = {.store = store, .open = open, .count = open_count};
    media_visitor visitor = {.context = &set, .visit = sweep_entry};
    media_outcome sure;
    if (store == NULL || !store->ready || (open == NULL && open_count > 0)) return MEDIA_REFUSED;
    sure = media_sure(store);
    if (sure != MEDIA_OK) return sure;
    release_closed(store, &set);
    return media_walk(store, (core_str_t){.ptr = SWEEP_FROM, .len = sizeof SWEEP_FROM - 1u}, &visitor);
}
