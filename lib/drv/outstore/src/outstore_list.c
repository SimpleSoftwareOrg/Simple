#include "lib/drv/outstore/src/outstore_parts.h"

#include <string.h>

typedef struct outstore_listed {
    uint32_t count;
    bool more;
} outstore_listed;

static const uint32_t HALF_DIVISOR = 2u;

static uint32_t find_index(const outstore_entry *entries, uint32_t start, uint32_t end, const outindex_digest *digest) {
    uint32_t left = start;
    uint32_t right = end;
    while (left < right) {
        const uint32_t middle = left + (right - left) / HALF_DIVISOR;
        const int32_t order = memcmp(entries[middle].digest.bytes, digest->bytes, OUTINDEX_DIGEST_BYTES);
        if (order == 0) return middle;
        if (order < 0) left = middle + 1u;
        else right = middle;
    }
    return end;
}

outstore_entry *outstore_entry_find(outstore *store, const outindex_digest *digest) {
    uint32_t spot = find_index(store->entries, 0u, store->memory_count, digest);
    if (spot < store->memory_count) return &store->entries[spot];
    spot = find_index(store->entries, store->memory_count, store->entry_count, digest);
    if (spot < store->entry_count) return &store->entries[spot];
    return NULL;
}

static bool mark_if_twice(outstore *store, outbook_place place, const outindex_digest *digest) {
    if (place != OUTBOOK_DISK) return false;
    const uint32_t spot = find_index(store->entries, 0u, store->memory_count, digest);
    if (spot >= store->memory_count) return false;
    store->entries[spot].twice = true;
    return true;
}

static void record_entry(outstore *store, outbook_place place, const ports_kfs_dirent_t *dirent, outstore_report *report) {
    outindex_digest digest;
    if (!outstore_parse_hex(dirent->name, dirent->name_len, &digest)) return;
    if (mark_if_twice(store, place, &digest)) return;
    if (store->entry_count >= OUTSTORE_FILES) {
        report->unseen++;
        return;
    }
    store->entries[store->entry_count] = (outstore_entry){.digest = digest, .size = dirent->size, .place = place};
    store->entry_count++;
}

static ports_kfs_err_t read_page(outstore *store, outbook_place place, core_str_t after, outstore_listed *listed) {
    const ports_kfs_t folder = store->config.folders[place];
    return folder.ops->list(folder.ctx, after, (ports_kfs_page_t){store->page, OUTSTORE_PAGE, &listed->count, &listed->more});
}

static outstore_rc read_page_held(outstore *store, outbook_place place, core_str_t after, outstore_listed *listed) {
    const outstore_rc said = outstore_said(outindex_hold(store->config.index));
    if (said != OUTSTORE_OK) return said;
    const ports_kfs_err_t err = read_page(store, place, after, listed);
    outindex_release(store->config.index);
    return err == PORTS_KFS_OK ? OUTSTORE_OK : OUTSTORE_FAILED;
}

static outstore_rc next_page(outstore *store, outbook_place place, core_str_t after, outstore_listed *listed) {
    if (read_page(store, place, after, listed) == PORTS_KFS_OK) return OUTSTORE_OK;
    return read_page_held(store, place, after, listed);
}

static outstore_rc list_folder(outstore *store, outbook_place place, outstore_report *report) {
    char after_text[OUTSTORE_NAME_BYTES];
    core_str_t after = {NULL, 0u};
    outstore_listed listed = {.count = 0u, .more = true};
    while (listed.more) {
        const outstore_rc said = next_page(store, place, after, &listed);
        if (said != OUTSTORE_OK) return said;
        for (uint32_t spot = 0; spot < listed.count; spot++) record_entry(store, place, &store->page[spot], report);
        if (listed.count == 0u) break;
        const ports_kfs_dirent_t *last = &store->page[listed.count - 1u];
        memcpy(after_text, last->name, last->name_len);
        after = (core_str_t){after_text, last->name_len};
    }
    return OUTSTORE_OK;
}

outstore_rc outstore_list(outstore *store, outstore_report *report) {
    store->entry_count = 0u;
    store->memory_count = 0u;
    outstore_rc said = list_folder(store, OUTBOOK_MEMORY, report);
    store->memory_count = store->entry_count;
    if (said == OUTSTORE_OK) said = list_folder(store, OUTBOOK_DISK, report);
    return said;
}
