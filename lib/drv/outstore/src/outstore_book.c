#include "lib/drv/outstore/src/outstore_parts.h"

static outstore_rc remove_quiet(const outstore *store, outbook_place place, core_str_t name) {
    const ports_kfs_t folder = store->config.folders[place];
    const ports_kfs_err_t err = folder.ops->remove(folder.ctx, name);
    return (err == PORTS_KFS_OK || err == PORTS_KFS_E_NOT_FOUND) ? OUTSTORE_OK : OUTSTORE_FAILED;
}

static outstore_rc keep_disk_copy(outstore *store, outstore_entry *entry, core_str_t name, bool remove_memory) {
    const ports_kfs_t disk = store->config.folders[OUTBOOK_DISK];
    size_t len = 0u;
    if (remove_memory && remove_quiet(store, OUTBOOK_MEMORY, name) != OUTSTORE_OK) return OUTSTORE_FAILED;
    entry->twice = false;
    const ports_kfs_err_t err = disk.ops->read_all(disk.ctx, name, (ports_room_t){store->config.room, store->config.room_bytes}, &len);
    if (err == PORTS_KFS_OK) {
        entry->place = OUTBOOK_DISK;
        entry->size = len;
        return OUTSTORE_OK;
    }
    if (err == PORTS_KFS_E_NOT_FOUND) {
        entry->gone = true;
        return OUTSTORE_OK;
    }
    return OUTSTORE_FAILED;
}

static outstore_rc resolve_one_twice(outstore *store, outstore_entry *entry) {
    const ports_kfs_t memory = store->config.folders[OUTBOOK_MEMORY];
    char text[OUTSTORE_NAME_BYTES];
    size_t len = 0u;
    const core_str_t name = outstore_hex(text, &entry->digest);
    const ports_kfs_err_t err = memory.ops->read_all(memory.ctx, name, (ports_room_t){store->config.room, store->config.room_bytes}, &len);
    if (err == PORTS_KFS_OK && outstore_hash_matches(store->config.room, len, &entry->digest)) {
        if (remove_quiet(store, OUTBOOK_DISK, name) != OUTSTORE_OK) return OUTSTORE_FAILED;
        entry->twice = false;
        entry->place = OUTBOOK_MEMORY;
        entry->size = len;
        return OUTSTORE_OK;
    }
    if (err == PORTS_KFS_OK || err == PORTS_KFS_E_TOO_BIG || err == PORTS_KFS_E_NOT_FOUND) {
        return keep_disk_copy(store, entry, name, err != PORTS_KFS_E_NOT_FOUND);
    }
    return OUTSTORE_FAILED;
}

outstore_rc outstore_resolve_twice(outstore *store) {
    for (uint32_t spot = 0; spot < store->memory_count; spot++) {
        if (!store->entries[spot].twice) continue;
        const outstore_rc said = resolve_one_twice(store, &store->entries[spot]);
        if (said != OUTSTORE_OK) return said;
    }
    return OUTSTORE_OK;
}

void outstore_count_rows(outstore *store) {
    outindex_result row;
    for (uint32_t spot = 0; spot < store->entry_count; spot++) store->entries[spot].rows = 0u;
    const uint32_t total = outindex_count(store->config.index);
    for (uint32_t number = 0; number < total; number++) {
        if (!outindex_at(store->config.index, number, &row)) break;
        outstore_entry *entry = outstore_entry_find(store, &row.digest);
        if (entry == NULL) continue;
        const uint64_t used_s = (uint64_t)row.hour * OUTSTORE_HOUR_S;
        if (entry->rows == 0u) {
            entry->workspace = row.workspace;
            entry->used_s = used_s;
        } else {
            if (entry->workspace != row.workspace) entry->workspace = 0u;
            if (used_s > entry->used_s) entry->used_s = used_s;
        }
        entry->rows++;
    }
}

uint32_t outstore_tight_wanted(const outstore *store) {
    const uint32_t count = outindex_count(store->config.index);
    return count + OUTSTORE_SPARE > OUTINDEX_KEYS ? count + OUTSTORE_SPARE - OUTINDEX_KEYS : 0u;
}

static outstore_rc pin_all(outstore *store) {
    outindex_pinned pinned;
    for (uint32_t place = 0; place < OUTINDEX_PLACES; place++) {
        const outstore_rc said = outstore_said(outindex_pins(store->config.index, place, &pinned));
        if (said != OUTSTORE_OK) return said;
        for (size_t spot = 0; spot < pinned.count; spot++) {
            const outbook_digest digest = outstore_book_digest(&pinned.digests[spot]);
            if (outbook_find(&store->book, &digest) != NULL && !outbook_pin(&store->book, &digest)) return OUTSTORE_FAILED;
        }
    }
    return OUTSTORE_OK;
}

static bool add_entry_to_book(outstore *store, const outstore_entry *entry) {
    if (entry->gone) return true;
    if (store->tight && entry->rows == 0u) return true;
    const outbook_output output = {
        .digest = outstore_book_digest(&entry->digest),
        .size = entry->size,
        .workspace = store->tight ? 1u : (entry->rows == 0u ? 0u : entry->workspace),
        .used_s = entry->rows == 0u ? store->config.start_s : entry->used_s,
        .place = entry->place,
    };
    const outbook_rc said = outbook_put(&store->book, &output);
    return said == OUTBOOK_ADDED || said == OUTBOOK_KNOWN;
}

outstore_rc outstore_fill_book(outstore *store, const outstore_round *round) {
    const uint64_t unlimited[OUTBOOK_PLACES] = {UINT64_MAX, UINT64_MAX};
    outbook_init(&store->book, &store->book_memory, store->tight ? unlimited : store->config.limits);
    for (uint32_t spot = 0; spot < store->entry_count; spot++) {
        if (!add_entry_to_book(store, &store->entries[spot])) return OUTSTORE_FAILED;
    }
    store->going_count = 0u;
    if (!store->tight) {
        for (uint32_t spot = 0; spot < round->ended_count; spot++) {
            const outstore_ended *ended = &round->ended[spot];
            uint32_t marked = outbook_done(&store->book, ended->workspace, ended->keep, ended->keep_count);
            if (marked > UINT32_MAX - store->going_count) store->going_count = UINT32_MAX;
            else store->going_count += marked;
        }
    }
    return pin_all(store);
}
