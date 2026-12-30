#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/media/src/media_internal.h"

typedef struct media_open_set {
    media_store *store;
    const uint32_t *open;
    uint32_t count;
    bool tally;
    media_usage found;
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

static media_page tally_final(media_open_set *set, const ports_kfs_dirent_t *entry) {
    unsigned char hash[MEDIA_HASH_BYTES];
    if (!media_final_hash(entry->name, entry->name_len, hash)) return MEDIA_PAGE_MORE;
    if (entry->size > UINT64_MAX - set->found.bytes) return MEDIA_PAGE_FAILED;
    set->found.bytes += entry->size;
    set->found.files++;
    return MEDIA_PAGE_MORE;
}

static media_page sweep_entry(void *context, const ports_kfs_dirent_t *entry) {
    media_open_set *set = context;
    ports_kfs_t files = set->store->config.files;
    ports_kfs_err_t removed;
    if (past_staging(entry)) return set->tally ? MEDIA_PAGE_MORE : MEDIA_PAGE_DONE;
    if (!media_is_staging(entry->name, entry->name_len)) return set->tally ? tally_final(set, entry) : MEDIA_PAGE_MORE;
    if (still_open(set, entry)) return MEDIA_PAGE_MORE;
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
    core_str_t from = {.ptr = SWEEP_FROM, .len = sizeof SWEEP_FROM - 1u};
    media_outcome walked;
    if (store == NULL || !store->ready || (open == NULL && open_count > 0)) return MEDIA_REFUSED;
    release_closed(store, &set);
    if (store->uncounted) {
        set.tally = true;
        from = (core_str_t){.ptr = "", .len = 0};
    }
    walked = media_walk(store, from, &visitor);
    if (walked == MEDIA_OK && set.tally) {
        store->used = set.found;
        store->uncounted = false;
    }
    return walked;
}
