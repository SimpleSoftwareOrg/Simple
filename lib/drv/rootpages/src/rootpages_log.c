#include <stddef.h>

#include "lib/drv/rootpages/src/rootpages_internal.h"

static ports_kfs_err_t log_read_all(void *context, core_str_t name, void *buffer, size_t capacity, size_t *bytes) {
    const root_memory *memory = context;
    const ports_kfs_t *files = &memory->host.config.files;
    return files->ops->read_all(files->ctx, name, buffer, capacity, bytes);
}

static ports_kfs_err_t log_read_at(void *context, core_str_t name, uint64_t offset, void *buffer, size_t capacity, size_t *bytes) {
    const root_memory *memory = context;
    const ports_kfs_t *files = &memory->host.config.files;
    return files->ops->read_at(files->ctx, name, offset, buffer, capacity, bytes);
}

static ports_kfs_err_t log_truncate(void *context, core_str_t name, uint64_t size) {
    (void)context;
    (void)name;
    (void)size;
    return PORTS_KFS_E_ARG;
}

static ports_kfs_err_t log_replace(void *context, core_str_t name, const void *bytes, size_t size, uint16_t mode) {
    (void)context;
    (void)name;
    (void)bytes;
    (void)size;
    (void)mode;
    return PORTS_KFS_E_ARG;
}

static ports_kfs_err_t log_append(void *context, core_str_t name, const void *bytes, size_t size) {
    (void)context;
    (void)name;
    (void)bytes;
    (void)size;
    return PORTS_KFS_E_ARG;
}

static ports_kfs_err_t log_list(void *context, core_str_t after, ports_kfs_dirent_t *entries, uint32_t capacity, uint32_t *count, bool *more) {
    (void)context;
    (void)after;
    (void)entries;
    (void)capacity;
    (void)count;
    (void)more;
    return PORTS_KFS_E_ARG;
}

static ports_kfs_err_t log_remove(void *context, core_str_t name) {
    (void)context;
    (void)name;
    return PORTS_KFS_E_ARG;
}

static ports_kfs_err_t log_free_bytes(void *context, uint64_t *bytes) {
    (void)context;
    (void)bytes;
    return PORTS_KFS_E_ARG;
}

static const ports_kfs_ops_t log_only_reads = {.read_all = log_read_all, .read_at = log_read_at, .truncate = log_truncate,
                                               .replace = log_replace, .append_sync = log_append, .list = log_list,
                                               .remove = log_remove, .free_bytes = log_free_bytes};

root_page_log root_pages_log(void *context) {
    root_memory *memory = context;
    const evhost *host = &memory->host;
    if (!evhost_is_open(host)) return (root_page_log){0};
    return (root_page_log){.plan = &host->plan, .versions = host->versions, .files = {.ops = &log_only_reads, .ctx = memory},
                           .name = host->config.file_name, .starts = evhost_starts(host), .end = evhost_synced_end(host)};
}
