#include "lib/drv/outstore/src/outstore_parts.h"

#include <string.h>

#include "lib/fmt/sha256/sha256.h"

outstore_rc outstore_said(outindex_rc said) {
    switch (said) {
        case OUTINDEX_OK:
            return OUTSTORE_OK;
        case OUTINDEX_BUSY:
            return OUTSTORE_BUSY;
        case OUTINDEX_FULL:
            return OUTSTORE_FULL;
        case OUTINDEX_NO_ROOM:
            return OUTSTORE_NO_ROOM;
        case OUTINDEX_DAMAGED:
            return OUTSTORE_DAMAGED;
        default:
            return OUTSTORE_FAILED;
    }
}

core_str_t outstore_hex(char text[OUTSTORE_NAME_BYTES], const outindex_digest *digest) {
    static const char digits[] = "0123456789abcdef";
    for (size_t spot = 0; spot < OUTINDEX_DIGEST_BYTES; spot++) {
        const uint8_t value = digest->bytes[spot];
        text[spot * 2u] = digits[value >> 4u];
        text[spot * 2u + 1u] = digits[value & 15u];
    }
    text[OUTSTORE_DIGEST_HEX] = '\0';
    return (core_str_t){text, OUTSTORE_DIGEST_HEX};
}

static bool hex_digit(uint8_t symbol, uint8_t *value) {
    if (symbol >= '0' && symbol <= '9') {
        *value = symbol - (uint8_t)'0';
        return true;
    }
    if (symbol >= 'a' && symbol <= 'f') {
        *value = symbol - (uint8_t)'a' + 10u;
        return true;
    }
    return false;
}

bool outstore_parse_hex(const char *name, size_t len, outindex_digest *digest) {
    if (name == NULL || len != OUTSTORE_DIGEST_HEX || digest == NULL) return false;
    for (size_t spot = 0; spot < OUTINDEX_DIGEST_BYTES; spot++) {
        uint8_t high = 0u;
        uint8_t low = 0u;
        if (!hex_digit((uint8_t)name[spot * 2u], &high)) return false;
        if (!hex_digit((uint8_t)name[spot * 2u + 1u], &low)) return false;
        digest->bytes[spot] = (((uint32_t)high << 4u) | (uint32_t)low) & 255u;
    }
    return true;
}

outbook_digest outstore_book_digest(const outindex_digest *digest) {
    outbook_digest result;
    memcpy(result.bytes, digest->bytes, sizeof result.bytes);
    return result;
}

bool outstore_hash_matches(const void *bytes, size_t len, const outindex_digest *digest) {
    uint8_t found[SHA256_BYTES];
    const void *source = len == 0u ? "" : bytes;
    if (!sha256_of(source, len, found)) return false;
    return memcmp(found, digest->bytes, sizeof found) == 0;
}

bool outstore_has_file(const outstore *store, outbook_place place, core_str_t name, size_t size) {
    const ports_kfs_t folder = store->config.folders[place];
    const uint64_t offset = size == 0u ? 0u : size - 1u;
    const size_t wanted = size == 0u ? 0u : 1u;
    uint8_t probe[2];
    size_t count = 0u;
    const ports_kfs_err_t err = folder.ops->read_at(folder.ctx, name, offset, probe, sizeof probe, &count);
    return err == PORTS_KFS_OK && count == wanted;
}

bool outstore_has_any(const outstore *store, core_str_t name, size_t size) {
    return outstore_has_file(store, OUTBOOK_MEMORY, name, size) || outstore_has_file(store, OUTBOOK_DISK, name, size);
}

static bool valid_config(const outstore_config *config) {
    if (config == NULL || config->index == NULL || config->room == NULL || config->room_bytes == 0u) return false;
    if (config->opener.open_file == NULL) return false;
    return config->folders[OUTBOOK_MEMORY].ops != NULL && config->folders[OUTBOOK_DISK].ops != NULL;
}

bool outstore_init(outstore *store, const outstore_config *config) {
    if (store == NULL || !valid_config(config)) return false;
    store->config = *config;
    store->waiting_count = 0u;
    store->entry_count = 0u;
    store->memory_count = 0u;
    store->gone_count = 0u;
    store->tight = false;
    for (size_t spot = 0; spot < OUTSTORE_CHECKED; spot++) store->is_checked[spot] = false;
    store->book_memory.rows = store->rows;
    store->book_memory.queues[0] = store->queues[0];
    store->book_memory.queues[1] = store->queues[1];
    store->book_memory.queues[2] = store->queues[2];
    store->book_memory.row_count = OUTBOOK_ROWS;
    outbook_init(&store->book, &store->book_memory, store->config.limits);
    return true;
}

outstore_rc outstore_pin(outstore *store, const outindex_digest *digests, size_t count) {
    if (store == NULL || (count > 0u && digests == NULL)) return OUTSTORE_ARGUMENT;
    return outstore_said(outindex_pin(store->config.index, digests, count));
}

outstore_rc outstore_unpin(outstore *store, const outindex_digest *digests, size_t count) {
    if (store == NULL || (count > 0u && digests == NULL)) return OUTSTORE_ARGUMENT;
    return outstore_said(outindex_unpin(store->config.index, digests, count));
}

static outindex_result *find_waiting(outstore *store, const outindex_digest *digest) {
    for (uint32_t spot = 0; spot < store->waiting_count; spot++) {
        if (memcmp(store->waiting[spot].key.bytes, digest->bytes, OUTINDEX_DIGEST_BYTES) == 0) return &store->waiting[spot];
    }
    return NULL;
}

static void merge_waiting(outindex_result *known, const outstore_owner *owner) {
    if (known->workspace != owner->workspace) known->workspace = 0u;
    if (owner->hour > known->hour) known->hour = owner->hour;
    known->edit = owner->edit;
}

outstore_rc outstore_use(outstore *store, const outindex_digest *digest, const outstore_owner *owner) {
    if (store == NULL || digest == NULL || owner == NULL) return OUTSTORE_ARGUMENT;
    outindex_result *known = find_waiting(store, digest);
    if (known != NULL) {
        merge_waiting(known, owner);
        return OUTSTORE_OK;
    }
    if (store->waiting_count == OUTSTORE_WAITING) {
        const outstore_rc flushed = outstore_note(store, NULL, 0u);
        if (flushed != OUTSTORE_OK) return flushed;
    }
    store->waiting[store->waiting_count] =
        (outindex_result){*digest, *digest, owner->workspace, owner->edit, owner->hour};
    store->waiting_count++;
    return OUTSTORE_OK;
}

static void settle_waiting_owners(outstore *store) {
    outindex_result known;
    for (uint32_t spot = 0; spot < store->waiting_count; spot++) {
        outindex_result *row = &store->waiting[spot];
        if (outindex_find(store->config.index, &row->key, &known) && known.workspace != row->workspace) {
            row->workspace = 0u;
        }
    }
}

static outstore_rc add_waiting_and_results(outstore *store, const outindex_result *results, size_t count) {
    outstore_rc said = OUTSTORE_OK;
    settle_waiting_owners(store);
    if (store->waiting_count > 0u) {
        said = outstore_said(outindex_add(store->config.index, store->waiting, store->waiting_count));
        if (said == OUTSTORE_OK) store->waiting_count = 0u;
    }
    if (said == OUTSTORE_OK && count > 0u) {
        said = outstore_said(outindex_add(store->config.index, results, count));
    }
    return said;
}

outstore_rc outstore_note(outstore *store, const outindex_result *results, size_t count) {
    if (store == NULL || (count > 0u && results == NULL)) return OUTSTORE_ARGUMENT;
    if (store->waiting_count == 0u && count == 0u) return OUTSTORE_OK;
    outstore_rc said = outstore_said(outindex_hold(store->config.index));
    if (said != OUTSTORE_OK) return said;
    said = add_waiting_and_results(store, results, count);
    outindex_release(store->config.index);
    return said;
}
