#include "lib/drv/outstore/src/outstore_parts.h"

#include "lib/fmt/sha256/sha256.h"

static outstore_rc write_bytes(outstore *store, core_str_t name, core_str_t bytes) {
    const ports_kfs_t memory = store->config.folders[OUTBOOK_MEMORY];
    const ports_kfs_t disk = store->config.folders[OUTBOOK_DISK];
    if (bytes.len <= store->config.limits[OUTBOOK_MEMORY]) {
        const ports_kfs_err_t err = memory.ops->replace(memory.ctx, name, (ports_bytes_t){bytes.ptr, bytes.len}, OUTSTORE_FILE_MODE);
        if (err == PORTS_KFS_OK) return OUTSTORE_OK;
        if (err != PORTS_KFS_E_NO_SPACE) return OUTSTORE_FAILED;
    }
    const ports_kfs_err_t err = disk.ops->replace(disk.ctx, name, (ports_bytes_t){bytes.ptr, bytes.len}, OUTSTORE_FILE_MODE);
    if (err == PORTS_KFS_OK) return OUTSTORE_OK;
    return err == PORTS_KFS_E_NO_SPACE ? OUTSTORE_NO_ROOM : OUTSTORE_FAILED;
}

static outstore_rc store_locked(outstore *store, core_str_t name, core_str_t bytes) {
    outstore_rc said = outstore_said(outindex_hold(store->config.index));
    if (said != OUTSTORE_OK) return said;
    if (!outstore_has_any(store, name, bytes.len)) said = write_bytes(store, name, bytes);
    outindex_release(store->config.index);
    return said;
}

static void unpin_quiet(outstore *store, const outindex_digest *digest, bool pinned) {
    if (pinned && outindex_unpin(store->config.index, digest, 1u) != OUTINDEX_OK && store->unpin_failed < UINT32_MAX) {
        store->unpin_failed++;
    }
}

static outstore_rc check_put_args(const outstore *store, core_str_t bytes, const outstore_owner *owner, const outindex_digest *digest) {
    if (store == NULL || owner == NULL || digest == NULL) return OUTSTORE_ARGUMENT;
    if (bytes.len > 0u && bytes.ptr == NULL) return OUTSTORE_ARGUMENT;
    return bytes.len > store->config.room_bytes ? OUTSTORE_TOO_LARGE : OUTSTORE_OK;
}

static outstore_rc put_after_hash(outstore *store, core_str_t bytes, const outstore_owner *owner, const outindex_digest *digest) {
    char text[OUTSTORE_NAME_BYTES];
    const core_str_t name = outstore_hex(text, digest);
    outstore_rc said = owner->pinned ? outstore_said(outindex_pin(store->config.index, digest, 1u)) : OUTSTORE_OK;
    if (said != OUTSTORE_OK) return said;
    if (!outstore_has_any(store, name, bytes.len)) said = store_locked(store, name, bytes);
    if (said == OUTSTORE_OK) said = outstore_use(store, digest, owner);
    if (said != OUTSTORE_OK) unpin_quiet(store, digest, owner->pinned);
    return said;
}

outstore_rc outstore_put(outstore *store, core_str_t bytes, const outstore_owner *owner, outindex_digest *digest) {
    const outstore_rc valid = check_put_args(store, bytes, owner, digest);
    if (valid != OUTSTORE_OK) return valid;
    const void *source = bytes.len == 0u ? "" : bytes.ptr;
    if (!sha256_of(source, bytes.len, digest->bytes)) return OUTSTORE_FAILED;
    return put_after_hash(store, bytes, owner, digest);
}

static outstore_rc map_foreign(ports_foreign_err err) {
    if (err == PORTS_FOREIGN_E_NOT_FOUND || err == PORTS_FOREIGN_E_NOT_PLAIN) return OUTSTORE_NOT_GIVEN;
    if (err == PORTS_FOREIGN_E_TOO_BIG) return OUTSTORE_TOO_LARGE;
    return OUTSTORE_FAILED;
}

outstore_rc outstore_put_file(outstore *store, const outstore_source *source, const outstore_owner *owner, outindex_digest *digest) {
    if (store == NULL || source == NULL || source->files == NULL || source->files->ops == NULL) return OUTSTORE_ARGUMENT;
    if (source->files->ops->read_once == NULL || owner == NULL || digest == NULL) return OUTSTORE_ARGUMENT;
    ports_foreign_room room = {.bytes = store->config.room, .cap = store->config.room_bytes, .len = 0u};
    const ports_foreign_err err = source->files->ops->read_once(source->files->context, source->name, &room);
    if (err != PORTS_FOREIGN_OK) return map_foreign(err);
    return outstore_put(store, (core_str_t){(const char *)room.bytes, room.len}, owner, digest);
}
