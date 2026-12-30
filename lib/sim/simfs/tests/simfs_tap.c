#include "lib/sim/simfs/tests/simfs_tap.h"

static bool should_fail(simfs_tap *tap, uint32_t kind, size_t len, bool is_probe) {
    if (tap->name_len != 0 && len != tap->name_len) return false;
    if (tap->probe_only && !is_probe) return false;
    if (tap->fail_kind != SIMFS_TAP_ANY && tap->fail_kind != kind) return false;
    tap->seen++;
    if (tap->fail_at != 0 && tap->seen == tap->fail_at) {
        tap->hit = true;
        return true;
    }
    return false;
}

static ports_kfs_err_t tap_read_all(void *context, core_str_t name, void *buffer, size_t capacity, size_t *bytes) {
    simfs_tap *tap = context;
    if (should_fail(tap, SIMFS_TAP_READ_ALL, name.len, buffer == NULL)) return PORTS_KFS_E_IO;
    return tap->base.ops->read_all(tap->base.ctx, name, buffer, capacity, bytes);
}

static ports_kfs_err_t tap_read_at(void *context, core_str_t name, uint64_t offset, void *buffer, size_t capacity, size_t *bytes) {
    simfs_tap *tap = context;
    if (should_fail(tap, SIMFS_TAP_READ_AT, name.len, false)) return PORTS_KFS_E_IO;
    return tap->base.ops->read_at(tap->base.ctx, name, offset, buffer, capacity, bytes);
}

static ports_kfs_err_t tap_replace(void *context, core_str_t name, const void *bytes, size_t count, uint16_t mode) {
    simfs_tap *tap = context;
    if (should_fail(tap, SIMFS_TAP_REPLACE, name.len, false)) {
        if (tap->after) {
            ports_kfs_err_t err = tap->base.ops->replace(tap->base.ctx, name, bytes, count, mode);
            if (err != PORTS_KFS_OK) return err;
        }
        return tap->no_space ? PORTS_KFS_E_NO_SPACE : PORTS_KFS_E_IO;
    }
    return tap->base.ops->replace(tap->base.ctx, name, bytes, count, mode);
}

static ports_kfs_err_t tap_append_sync(void *context, core_str_t name, const void *bytes, size_t count) {
    simfs_tap *tap = context;
    return tap->base.ops->append_sync(tap->base.ctx, name, bytes, count);
}

static ports_kfs_err_t tap_truncate(void *context, core_str_t name, uint64_t size) {
    simfs_tap *tap = context;
    return tap->base.ops->truncate(tap->base.ctx, name, size);
}

static ports_kfs_err_t tap_remove(void *context, core_str_t name) {
    simfs_tap *tap = context;
    tap->removes++;
    if (tap->fail_removes && (tap->name_len == 0 || name.len == tap->name_len)) return PORTS_KFS_E_IO;
    if (should_fail(tap, SIMFS_TAP_REMOVE, name.len, false)) {
        if (tap->after && tap->base.ops->remove(tap->base.ctx, name) != PORTS_KFS_OK) return PORTS_KFS_E_IO;
        return PORTS_KFS_E_IO;
    }
    return tap->base.ops->remove(tap->base.ctx, name);
}

static ports_kfs_err_t tap_list(void *context, core_str_t after, ports_kfs_dirent_t *out, uint32_t capacity, uint32_t *count, bool *more) {
    simfs_tap *tap = context;
    tap->lists++;
    if (tap->fail_lists) return PORTS_KFS_E_IO;
    if (tap->empty_more) {
        *count = 0;
        *more = true;
        return PORTS_KFS_OK;
    }
    if (should_fail(tap, SIMFS_TAP_LIST, 0, false)) return PORTS_KFS_E_IO;
    return tap->base.ops->list(tap->base.ctx, after, out, capacity, count, more);
}

static ports_kfs_err_t tap_free(void *context, uint64_t *free_bytes) {
    simfs_tap *tap = context;
    if (should_fail(tap, SIMFS_TAP_FREE, 0, false)) return PORTS_KFS_E_IO;
    return tap->base.ops->free_bytes(tap->base.ctx, free_bytes);
}

ports_kfs_t simfs_tap_port(simfs_tap *tap, ports_kfs_t base) {
    tap->base = base;
    tap->ops = (ports_kfs_ops_t){
        .read_all = tap_read_all,
        .read_at = tap_read_at,
        .replace = tap_replace,
        .append_sync = tap_append_sync,
        .truncate = tap_truncate,
        .remove = tap_remove,
        .list = tap_list,
        .free_bytes = tap_free,
    };
    return (ports_kfs_t){.ops = &tap->ops, .ctx = tap};
}
