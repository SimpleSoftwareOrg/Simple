#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/media/src/media_internal.h"

typedef struct media_tally {
    const media_index *index;
    media_usage *usage;
} media_tally;

static media_page visit_page(const media_store *store, uint32_t count, const media_visitor *visitor) {
    media_page page = MEDIA_PAGE_MORE;
    for (uint32_t index = 0; index < count && page == MEDIA_PAGE_MORE; index++) {
        const ports_kfs_dirent_t *entry = &store->listing[index];
        page = entry->name_len > PORTS_KFS_NAME_MAX ? MEDIA_PAGE_FAILED : visitor->visit(visitor->context, entry);
    }
    return page;
}

media_outcome media_fail(media_store *store) {
    store->uncounted = true;
    return MEDIA_DISK;
}

media_outcome media_walk(media_store *store, core_str_t from, const media_visitor *visitor) {
    ports_kfs_t files = store->config.files;
    char after[PORTS_KFS_NAME_MAX + 1u];
    bool more = true;
    while (more) {
        uint32_t count = 0;
        media_page page;
        if (files.ops->list(files.ctx, from, (ports_kfs_page_t){store->listing, MEDIA_LISTING, &count, &more}) != PORTS_KFS_OK) return media_fail(store);
        if (count == 0 || count > MEDIA_LISTING) return count == 0 && !more ? MEDIA_OK : media_fail(store);
        page = visit_page(store, count, visitor);
        if (page != MEDIA_PAGE_MORE) return page == MEDIA_PAGE_DONE ? MEDIA_OK : media_fail(store);
        from = (core_str_t){.ptr = after, .len = store->listing[count - 1u].name_len};
        memcpy(after, store->listing[count - 1u].name, from.len);
    }
    return MEDIA_OK;
}

static media_page tally_entry(void *context, const ports_kfs_dirent_t *entry) {
    const media_tally *tally = context;
    unsigned char hash[MEDIA_HASH_BYTES];
    if (!media_final_hash(entry->name, entry->name_len, hash)) return MEDIA_PAGE_MORE;
    if (tally->index != NULL && tally->index->known(tally->index->context, hash)) return MEDIA_PAGE_MORE;
    if (entry->size > UINT64_MAX - tally->usage->bytes) return MEDIA_PAGE_FAILED;
    tally->usage->bytes += entry->size;
    tally->usage->files++;
    return MEDIA_PAGE_MORE;
}

static media_outcome tallied(media_store *store, media_tally *tally) {
    media_visitor visitor = {.context = tally, .visit = tally_entry};
    *tally->usage = (media_usage){.bytes = 0, .files = 0};
    return media_walk(store, (core_str_t){.ptr = "", .len = 0}, &visitor);
}

media_outcome media_count(media_store *store) {
    media_usage found;
    media_tally tally = {.index = NULL, .usage = &found};
    const media_outcome counted = tallied(store, &tally);
    store->uncounted = counted != MEDIA_OK;
    if (!store->uncounted) store->used = found;
    return counted;
}

media_outcome media_orphans(media_store *store, const media_index *index, media_usage *orphans) {
    media_tally tally = {.index = index, .usage = orphans};
    if (orphans != NULL) *orphans = (media_usage){.bytes = 0, .files = 0};
    if (store == NULL || !store->ready || orphans == NULL || index == NULL || index->known == NULL) return MEDIA_REFUSED;
    return tallied(store, &tally);
}

static media_page clear_entry(void *context, const ports_kfs_dirent_t *entry) {
    const media_store *store = context;
    ports_kfs_t files = store->config.files;
    unsigned char hash[MEDIA_HASH_BYTES];
    ports_kfs_err_t removed;
    bool ours = media_is_staging(entry->name, entry->name_len) || media_final_hash(entry->name, entry->name_len, hash);
    if (!ours) return MEDIA_PAGE_MORE;
    removed = files.ops->remove(files.ctx, (core_str_t){.ptr = entry->name, .len = entry->name_len});
    return removed == PORTS_KFS_OK || removed == PORTS_KFS_E_NOT_FOUND ? MEDIA_PAGE_MORE : MEDIA_PAGE_FAILED;
}

media_outcome media_clear(media_store *store) {
    media_visitor visitor = {.context = store, .visit = clear_entry};
    media_outcome cleared;
    if (store == NULL || !store->ready) return MEDIA_REFUSED;
    cleared = media_walk(store, (core_str_t){.ptr = "", .len = 0}, &visitor);
    memset(store->promised, 0, sizeof store->promised);
    if (cleared != MEDIA_OK) return cleared;
    store->used = (media_usage){.bytes = 0, .files = 0};
    store->uncounted = false;
    return MEDIA_OK;
}
