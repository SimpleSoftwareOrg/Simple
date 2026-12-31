#include "lib/drv/outstore/src/outstore_parts.h"

#include <string.h>

typedef struct outstore_carry_state {
    uint32_t orders;
    uint32_t freed_rows;
    uint32_t wanted;
    uint64_t moved_bytes;
    bool stop;
} outstore_carry_state;

static outstore_entry *entry_of_book(outstore *store, const outbook_digest *book_digest) {
    outindex_digest digest;
    memcpy(digest.bytes, book_digest->bytes, sizeof digest.bytes);
    return outstore_entry_find(store, &digest);
}

static outstore_rc remove_file(const outstore *store, outbook_place place, core_str_t name) {
    const ports_kfs_t folder = store->config.folders[place];
    const ports_kfs_err_t err = folder.ops->remove(folder.ctx, name);
    return (err == PORTS_KFS_OK || err == PORTS_KFS_E_NOT_FOUND) ? OUTSTORE_OK : OUTSTORE_FAILED;
}

static outstore_rc carry_drop(outstore *store, const outbook_order *order, outstore_report *report, outstore_carry_state *state) {
    char text[OUTSTORE_NAME_BYTES];
    outstore_entry *entry = entry_of_book(store, &order->digest);
    if (entry == NULL) return OUTSTORE_FAILED;
    if (remove_file(store, order->from, outstore_hex(text, &entry->digest)) != OUTSTORE_OK) return OUTSTORE_FAILED;
    if (!outbook_carried(&store->book, order)) return OUTSTORE_FAILED;
    entry->gone = true;
    report->dropped++;
    state->freed_rows += entry->rows;
    return OUTSTORE_OK;
}

static outstore_rc lose_entry(outstore *store, outstore_entry *entry, const outbook_order *order, outstore_report *report) {
    if (!outbook_lose(&store->book, &order->digest)) return OUTSTORE_FAILED;
    entry->gone = true;
    report->lost++;
    return OUTSTORE_OK;
}

static outstore_rc finish_move(outstore *store, const outbook_order *order, outstore_report *report, outstore_carry_state *state) {
    char text[OUTSTORE_NAME_BYTES];
    outstore_entry *entry = entry_of_book(store, &order->digest);
    const ports_kfs_t disk = store->config.folders[OUTBOOK_DISK];
    const core_str_t name = outstore_hex(text, &entry->digest);
    const ports_kfs_err_t err = disk.ops->replace(disk.ctx, name, (ports_bytes_t){store->config.room, order->size}, OUTSTORE_FILE_MODE);
    if (err == PORTS_KFS_E_NO_SPACE) {
        report->disk_full = true;
        state->stop = true;
        return OUTSTORE_OK;
    }
    if (err != PORTS_KFS_OK || remove_file(store, OUTBOOK_MEMORY, name) != OUTSTORE_OK) return OUTSTORE_FAILED;
    if (!outbook_carried(&store->book, order)) return OUTSTORE_FAILED;
    entry->place = OUTBOOK_DISK;
    report->moved++;
    state->moved_bytes += order->size;
    return OUTSTORE_OK;
}

static outstore_rc carry_move(outstore *store, const outbook_order *order, outstore_report *report, outstore_carry_state *state) {
    char text[OUTSTORE_NAME_BYTES];
    size_t len = 0u;
    outstore_entry *entry = entry_of_book(store, &order->digest);
    if (entry == NULL) return OUTSTORE_FAILED;
    const ports_kfs_t memory = store->config.folders[OUTBOOK_MEMORY];
    const core_str_t name = outstore_hex(text, &entry->digest);
    const ports_kfs_err_t err = memory.ops->read_all(memory.ctx, name, (ports_room_t){store->config.room, store->config.room_bytes}, &len);
    if (err == PORTS_KFS_E_NOT_FOUND) return lose_entry(store, entry, order, report);
    if (err != PORTS_KFS_OK) return OUTSTORE_FAILED;
    if (!outstore_hash_matches(store->config.room, len, &entry->digest)) {
        if (remove_file(store, OUTBOOK_MEMORY, name) != OUTSTORE_OK) return OUTSTORE_FAILED;
        return lose_entry(store, entry, order, report);
    }
    outbook_order actual = *order;
    actual.size = len;
    return finish_move(store, &actual, report, state);
}

static bool turn_limit_hit(const outstore *store, const outstore_carry_state *state) {
    return !store->tight && (state->orders >= OUTSTORE_TURN_ORDERS || state->moved_bytes >= OUTSTORE_TURN_BYTES);
}

static bool stop_before_order(const outstore *store, const outstore_carry_state *state, bool *more) {
    if (store->tight && state->freed_rows >= state->wanted) return true;
    if (turn_limit_hit(store, state)) {
        *more = true;
        return true;
    }
    return false;
}

static outstore_rc carry_one_order(outstore *store, const outbook_order *order, outstore_report *report, outstore_carry_state *state) {
    if (order->kind == OUTBOOK_DROP) return carry_drop(store, order, report, state);
    return carry_move(store, order, report, state);
}

outstore_rc outstore_carry_orders(outstore *store, const outstore_round *round, outstore_report *report, bool *more) {
    outstore_carry_state state = {.wanted = store->tight ? outstore_tight_wanted(store) : 0u};
    const uint64_t now_s = store->tight ? UINT64_MAX : round->now_s;
    outbook_order order;
    if (store->tight && state.wanted == 0u) return OUTSTORE_OK;
    while (!state.stop && outbook_next(&store->book, now_s, &order)) {
        if (stop_before_order(store, &state, more)) break;
        const outstore_rc said = carry_one_order(store, &order, report, &state);
        if (said != OUTSTORE_OK) return said;
        state.orders++;
    }
    return OUTSTORE_OK;
}

static bool is_missing_in(const outstore *store, outbook_place place, core_str_t name, bool *failed) {
    const ports_kfs_t folder = store->config.folders[place];
    size_t count = 0u;
    const ports_kfs_err_t err = folder.ops->read_at(folder.ctx, name, (ports_kfs_window_t){0u, NULL, 0u}, &count);
    if (err == PORTS_KFS_E_NOT_FOUND) return true;
    if (err != PORTS_KFS_OK) *failed = true;
    return false;
}

static bool row_is_gone(outstore *store, const outindex_digest *digest, bool *failed) {
    char text[OUTSTORE_NAME_BYTES];
    const outstore_entry *entry = outstore_entry_find(store, digest);
    if (entry != NULL && !entry->gone) return false;
    const core_str_t name = outstore_hex(text, digest);
    const bool no_memory = is_missing_in(store, OUTBOOK_MEMORY, name, failed);
    const bool no_disk = is_missing_in(store, OUTBOOK_DISK, name, failed);
    return no_memory && no_disk && !*failed;
}

outstore_rc outstore_drop_rows(outstore *store, outstore_report *report) {
    outindex_result row;
    bool failed = false;
    store->gone_count = 0u;
    const uint32_t total = outindex_count(store->config.index);
    for (uint32_t number = 0; number < total && !failed; number++) {
        if (!outindex_at(store->config.index, number, &row)) break;
        if (row_is_gone(store, &row.digest, &failed)) {
            store->gone[store->gone_count] = row.key;
            store->gone_count++;
        }
    }
    if (failed) return OUTSTORE_FAILED;
    if (store->gone_count == 0u) return OUTSTORE_OK;
    const outstore_rc said = outstore_said(outindex_drop(store->config.index, store->gone, store->gone_count));
    if (said != OUTSTORE_NO_ROOM) return said;
    report->disk_full = true;
    return OUTSTORE_OK;
}
