#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/media/src/media_internal.h"

typedef enum media_page { MEDIA_PAGE_MORE = 0, MEDIA_PAGE_DONE, MEDIA_PAGE_FAILED } media_page;

typedef struct media_open_set {
    const uint32_t *open;
    uint32_t count;
} media_open_set;

static const char SWEEP_FROM[] = "part";
static const char STAGING_PREFIX[] = "part-";

static bool past_staging(const ports_kfs_dirent_t *entry) {
    size_t compared = entry->name_len < MEDIA_STAGING_PREFIX_BYTES ? entry->name_len : MEDIA_STAGING_PREFIX_BYTES;
    return memcmp(entry->name, STAGING_PREFIX, compared) > 0;
}

static bool still_open(const media_open_set *set, const ports_kfs_dirent_t *entry) {
    uint32_t upload = 0;
    if (!media_staging_upload(entry->name, entry->name_len, &upload)) return false;
    for (uint32_t index = 0; index < set->count; index++) {
        if (set->open[index] == upload) return true;
    }
    return false;
}

static media_page sweep_page(media_store *store, const media_open_set *set, uint32_t count) {
    ports_kfs_t files = store->config.files;
    for (uint32_t index = 0; index < count; index++) {
        const ports_kfs_dirent_t *entry = &store->listing[index];
        ports_kfs_err_t removed;
        if (entry->name_len > PORTS_KFS_NAME_MAX || past_staging(entry)) return MEDIA_PAGE_DONE;
        if (!media_is_staging(entry->name, entry->name_len) || still_open(set, entry)) continue;
        removed = files.ops->remove(files.ctx, (core_str_t){.ptr = entry->name, .len = entry->name_len});
        if (removed != PORTS_KFS_OK && removed != PORTS_KFS_E_NOT_FOUND) return MEDIA_PAGE_FAILED;
    }
    return MEDIA_PAGE_MORE;
}

static media_outcome swept(media_store *store, const media_open_set *set) {
    ports_kfs_t files = store->config.files;
    media_name after;
    core_str_t from = {.ptr = after.text, .len = sizeof SWEEP_FROM - 1u};
    bool more = true;
    memcpy(after.text, SWEEP_FROM, sizeof SWEEP_FROM);
    while (more) {
        uint32_t count = 0;
        media_page page;
        if (files.ops->list(files.ctx, from, store->listing, MEDIA_LISTING, &count, &more) != PORTS_KFS_OK) return MEDIA_DISK;
        if (count == 0 || count > MEDIA_LISTING) return count == 0 && !more ? MEDIA_OK : MEDIA_DISK;
        page = sweep_page(store, set, count);
        if (page != MEDIA_PAGE_MORE) return page == MEDIA_PAGE_DONE ? MEDIA_OK : MEDIA_DISK;
        from.len = store->listing[count - 1u].name_len;
        memcpy(after.text, store->listing[count - 1u].name, from.len);
    }
    return MEDIA_OK;
}

media_outcome media_sweep(media_store *store, const uint32_t *open, uint32_t open_count) {
    media_open_set set = {.open = open, .count = open_count};
    if (store == NULL || !store->ready || (open == NULL && open_count > 0)) return MEDIA_REFUSED;
    return swept(store, &set);
}
