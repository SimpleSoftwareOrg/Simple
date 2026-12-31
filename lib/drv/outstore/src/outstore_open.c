#include "lib/drv/outstore/src/outstore_parts.h"

#include <errno.h>
#include <limits.h>
#include <string.h>

static uint32_t checked_slot(const outindex_digest *digest) {
    uint32_t number = 0u;
    memcpy(&number, digest->bytes, sizeof number);
    return number % OUTSTORE_CHECKED;
}

static bool is_remembered(const outstore *store, const outindex_digest *digest) {
    const uint32_t slot = checked_slot(digest);
    return store->is_checked[slot] && memcmp(store->checked[slot].bytes, digest->bytes, OUTINDEX_DIGEST_BYTES) == 0;
}

static void remember_digest(outstore *store, const outindex_digest *digest) {
    const uint32_t slot = checked_slot(digest);
    store->checked[slot] = *digest;
    store->is_checked[slot] = true;
}

static outstore_rc remove_damaged(ports_kfs_t folder, core_str_t name) {
    const ports_kfs_err_t err = folder.ops->remove(folder.ctx, name);
    return (err == PORTS_KFS_OK || err == PORTS_KFS_E_NOT_FOUND) ? OUTSTORE_MISSING : OUTSTORE_FAILED;
}

static outstore_rc verify_read(outstore *store, ports_kfs_t folder, core_str_t name, const outindex_digest *digest) {
    size_t len = 0u;
    const ports_kfs_err_t err = folder.ops->read_all(folder.ctx, name, (ports_room_t){store->config.room, store->config.room_bytes}, &len);
    if (err == PORTS_KFS_E_NOT_FOUND) return OUTSTORE_MISSING;
    if (err == PORTS_KFS_E_TOO_BIG) return OUTSTORE_TOO_LARGE;
    if (err != PORTS_KFS_OK) return OUTSTORE_FAILED;
    if (outstore_hash_matches(store->config.room, len, digest)) {
        remember_digest(store, digest);
        return OUTSTORE_OK;
    }
    return remove_damaged(folder, name);
}

static outstore_rc verify_under_lock(outstore *store, outbook_place place, core_str_t name, const outindex_digest *digest) {
    const ports_kfs_t folder = store->config.folders[place];
    if (outstore_said(outindex_hold(store->config.index)) != OUTSTORE_OK) return OUTSTORE_MISSING;
    const outstore_rc said = verify_read(store, folder, name, digest);
    outindex_release(store->config.index);
    return said;
}

static outstore_rc check_place(outstore *store, outbook_place place, core_str_t name, const outindex_digest *digest) {
    const ports_kfs_t folder = store->config.folders[place];
    size_t len = 0u;
    const ports_kfs_err_t err = folder.ops->read_all(folder.ctx, name, (ports_room_t){store->config.room, store->config.room_bytes}, &len);
    if (err == PORTS_KFS_E_NOT_FOUND) return OUTSTORE_MISSING;
    if (err == PORTS_KFS_E_TOO_BIG) return OUTSTORE_TOO_LARGE;
    if (err != PORTS_KFS_OK) return OUTSTORE_FAILED;
    if (outstore_hash_matches(store->config.room, len, digest)) {
        remember_digest(store, digest);
        return OUTSTORE_OK;
    }
    return verify_under_lock(store, place, name, digest);
}

static outstore_rc open_place(outstore *store, outbook_place place, core_str_t name, const outindex_digest *digest) {
    if (!is_remembered(store, digest)) {
        const outstore_rc checked = check_place(store, place, name, digest);
        if (checked != OUTSTORE_OK) return checked;
    }
    return OUTSTORE_OK;
}

static outstore_rc try_open_place(outstore *store, outbook_place place, const outindex_digest *digest, int32_t *descriptor) {
    char text[OUTSTORE_NAME_BYTES];
    const core_str_t name = outstore_hex(text, digest);
    const outstore_rc checked = open_place(store, place, name, digest);
    if (checked != OUTSTORE_OK) return checked;
    const int64_t opened = store->config.opener.ops->open_file(store->config.opener.context, place, name.ptr);
    if (opened == -(int64_t)ENOENT) return OUTSTORE_MISSING;
    if (opened < 0 || opened > INT32_MAX) return OUTSTORE_FAILED;
    *descriptor = opened & INT32_MAX;
    return OUTSTORE_OK;
}

outstore_rc outstore_open(outstore *store, const outindex_digest *digest, int32_t *descriptor) {
    if (store == NULL || digest == NULL || descriptor == NULL) return OUTSTORE_ARGUMENT;
    for (uint32_t index = 0; index < OUTBOOK_PLACES; index++) {
        const outbook_place place = index == 0u ? OUTBOOK_MEMORY : OUTBOOK_DISK;
        const outstore_rc said = try_open_place(store, place, digest, descriptor);
        if (said != OUTSTORE_MISSING) return said;
    }
    return OUTSTORE_MISSING;
}
