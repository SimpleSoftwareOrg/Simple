#include "apps/factory/disk_watch/disk_watch_sys.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

extern int32_t clock_gettime(int32_t clock_id, struct timespec *stamp);
extern int32_t nanosleep(const struct timespec *req, struct timespec *rem);
extern int64_t syscall(int64_t number, ...);
extern int32_t fstatat(int32_t dir_fd, const char *path, struct stat *buf, int32_t flags);

enum {
    DW_SYS_O_DIRECTORY = 00200000,
    DW_SYS_O_NOFOLLOW = 00400000,
    DW_SYS_O_CLOEXEC = 02000000,
    DW_SYS_AT_SYMLINK_NOFOLLOW = 0x100,
    DW_SYS_AT_EMPTY_PATH = 0x1000,
    DW_SYS_STATX_BASIC = 0x7ff,
    DW_SYS_STATX_MOUNT_ROOT = 0x2000,
    DW_SYS_CLOCK_MONO = 1,
    DW_SYS_MS_PER_SEC = 1000,
    DW_SYS_NS_PER_MS = 1000000,
    DW_SYS_RECLEN_AT = 16,
    DW_SYS_NAME_AT = 19,
    DW_SYS_DIRENT_MIN = 20,
    DW_SYS_REST_CHUNK_MS = 1000,
    DW_SYS_PSI_BYTES = 256
};

typedef struct dw_sys_scan_t {
    disk_watch_sys_ctx_t *sys;
    uint64_t root_dev;
    const disk_watch_entry_ops_t *ops;
    void *cb_ctx;
    bool broken;
} dw_sys_scan_t;

static uint64_t dw_sys_now_ms(void *ctx) {
    struct timespec stamp;
    (void)ctx;
    if (clock_gettime(DW_SYS_CLOCK_MONO, &stamp) != 0) {
        return 0u;
    }
    uint64_t secs = stamp.tv_sec > 0 ? (uint64_t)stamp.tv_sec : 0u;
    uint64_t nanos = stamp.tv_nsec > 0 ? (uint64_t)stamp.tv_nsec : 0u;
    return secs * DW_SYS_MS_PER_SEC + nanos / DW_SYS_NS_PER_MS;
}

static void dw_sys_rest_ms(void *ctx, uint64_t millis) {
    struct timespec req;
    struct timespec rem;
    (void)ctx;
    req.tv_sec = (time_t)(millis / DW_SYS_MS_PER_SEC);
    req.tv_nsec = (long)((millis % DW_SYS_MS_PER_SEC) * DW_SYS_NS_PER_MS);
    while (nanosleep(&req, &rem) != 0 && errno == EINTR) {
        req = rem;
    }
}

static bool dw_sys_check_out(void *ctx) {
    struct pollfd pfd;
    int32_t ret = 0;
    (void)ctx;
    pfd.fd = STDOUT_FILENO;
    pfd.events = 0;
    pfd.revents = 0;
    do {
        ret = (int32_t)poll(&pfd, 1u, 0);
    } while (ret < 0 && errno == EINTR);
    if (ret < 0) {
        return false;
    }
    return (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) == 0;
}

static bool dw_sys_write_all(void *ctx, const char *data, size_t len) {
    ssize_t got = 0;
    (void)ctx;
    do {
        got = write(STDOUT_FILENO, data, len);
    } while (got < 0 && errno == EINTR);
    return got == (ssize_t)len;
}

static bool dw_sys_mul_ok(uint64_t left, uint64_t right, uint64_t *out) {
    if (right > 0u && left > UINT64_MAX / right) {
        return false;
    }
    *out = left * right;
    return true;
}

static bool dw_sys_is_mount(disk_watch_sys_ctx_t *sys, int32_t dir_fd, uint64_t dev) {
    struct stat parent;
    memset(&sys->stx_buf, 0, sizeof sys->stx_buf);
    long ret = syscall(SYS_statx, (int)dir_fd, "", DW_SYS_AT_EMPTY_PATH, DW_SYS_STATX_BASIC, &sys->stx_buf);
    if (ret == 0 && (sys->stx_buf.stx_attributes_mask & DW_SYS_STATX_MOUNT_ROOT) != 0u) {
        return (sys->stx_buf.stx_attributes & DW_SYS_STATX_MOUNT_ROOT) != 0u;
    }
    if (fstatat(dir_fd, "..", &parent, 0) != 0) {
        return false;
    }
    return (uint64_t)parent.st_dev != dev;
}

static int32_t dw_sys_open_root(disk_watch_sys_ctx_t *sys, const disk_watch_root_t *root, struct stat *facts) {
    int32_t dir_fd = open(root->path, O_RDONLY | DW_SYS_O_DIRECTORY | DW_SYS_O_NOFOLLOW | DW_SYS_O_CLOEXEC);
    if (dir_fd < 0) {
        return -1;
    }
    if (fstat(dir_fd, facts) != 0 || !S_ISDIR(facts->st_mode)) {
        (void)close(dir_fd);
        return -1;
    }
    if (root->mount_only && !dw_sys_is_mount(sys, dir_fd, (uint64_t)facts->st_dev)) {
        (void)close(dir_fd);
        return -1;
    }
    return dir_fd;
}

static bool dw_sys_fill_vfs(int32_t dir_fd, const struct stat *facts, disk_watch_root_info_t *info) {
    struct statvfs vfs;
    uint64_t free_bytes = 0u;
    uint64_t size_bytes = 0u;
    if (fstatvfs(dir_fd, &vfs) != 0) {
        return false;
    }
    if (!dw_sys_mul_ok((uint64_t)vfs.f_bavail, (uint64_t)vfs.f_frsize, &free_bytes)) {
        return false;
    }
    if (!dw_sys_mul_ok((uint64_t)vfs.f_blocks, (uint64_t)vfs.f_frsize, &size_bytes) || size_bytes == 0u || free_bytes > size_bytes) {
        return false;
    }
    info->readable = true;
    info->dev = (uint64_t)facts->st_dev;
    info->ino = (uint64_t)facts->st_ino;
    info->free_bytes = free_bytes;
    info->size_bytes = size_bytes;
    return true;
}

static bool dw_sys_root_stat(void *ctx, const disk_watch_root_t *root, disk_watch_root_info_t *info) {
    disk_watch_sys_ctx_t *sys = ctx;
    struct stat facts;
    int32_t dir_fd = dw_sys_open_root(sys, root, &facts);
    if (dir_fd < 0) {
        return false;
    }
    bool vfs_ok = dw_sys_fill_vfs(dir_fd, &facts, info);
    (void)close(dir_fd);
    return vfs_ok;
}

static const char *dw_sys_next_dirent(const unsigned char *buf, size_t *pos, size_t len) {
    size_t rem = len - *pos;
    uint16_t reclen = 0u;
    if (rem < DW_SYS_DIRENT_MIN) {
        return NULL;
    }
    memcpy(&reclen, buf + *pos + DW_SYS_RECLEN_AT, sizeof reclen);
    if (reclen < DW_SYS_DIRENT_MIN || reclen > rem) {
        return NULL;
    }
    const char *name = (const char *)(buf + *pos + DW_SYS_NAME_AT);
    if (memchr(name, '\0', reclen - DW_SYS_NAME_AT) == NULL || name[0] == '\0') {
        return NULL;
    }
    *pos += reclen;
    return name;
}

static bool dw_sys_handle_dirent(dw_sys_scan_t *scan, int32_t dir_fd, const char *name) {
    struct stat child;
    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
        return true;
    }
    if (fstatat(dir_fd, name, &child, DW_SYS_AT_SYMLINK_NOFOLLOW) != 0) {
        scan->broken = scan->broken || errno != ENOENT;
        return true;
    }
    if (!S_ISDIR(child.st_mode) || (uint64_t)child.st_dev != scan->root_dev) {
        return true;
    }
    disk_watch_entry_t entry = {name, strlen(name), (uint64_t)child.st_dev, (uint64_t)child.st_ino};
    return scan->ops->handle(scan->cb_ctx, &entry);
}

static bool dw_sys_scan_batch(dw_sys_scan_t *scan, int32_t dir_fd, size_t len) {
    size_t pos = 0u;
    while (pos < len) {
        const char *name = dw_sys_next_dirent(scan->sys->dents_buf, &pos, len);
        if (name == NULL) {
            scan->broken = true;
            return false;
        }
        if (!dw_sys_handle_dirent(scan, dir_fd, name)) {
            return false;
        }
    }
    return true;
}

static bool dw_sys_read_dir(dw_sys_scan_t *scan, int32_t dir_fd) {
    for (;;) {
        long got = syscall(SYS_getdents64, (int)dir_fd, scan->sys->dents_buf, sizeof scan->sys->dents_buf);
        if (got < 0) {
            return false;
        }
        if (got == 0 || !dw_sys_scan_batch(scan, dir_fd, (size_t)got)) {
            return !scan->broken;
        }
    }
}

static bool dw_sys_list_folders(void *ctx, const disk_watch_list_req_t *req) {
    disk_watch_sys_ctx_t *sys = ctx;
    struct stat facts;
    int32_t dir_fd = dw_sys_open_root(sys, req->root, &facts);
    if (dir_fd < 0) {
        return false;
    }
    if ((uint64_t)facts.st_dev != req->root_dev) {
        (void)close(dir_fd);
        return false;
    }
    dw_sys_scan_t scan = {sys, req->root_dev, req->ops, req->cb_ctx, false};
    bool ok_read = dw_sys_read_dir(&scan, dir_fd);
    (void)close(dir_fd);
    return ok_read;
}

static uint64_t dw_sys_wrap_now(void *ctx) {
    disk_watch_wrap_t *wrap = ctx;
    if (!wrap->walk_started) {
        wrap->walk_started = true;
        wrap->walk_start_ms = dw_sys_now_ms(NULL);
        return wrap->walk_start_ms;
    }
    if (wrap->walk_aborted) {
        return wrap->walk_start_ms + wrap->walk_limit_ms;
    }
    if (wrap->tick_ops != NULL && !wrap->tick_ops->on_tick(wrap->tick_ctx)) {
        wrap->walk_aborted = true;
        return wrap->walk_start_ms + wrap->walk_limit_ms;
    }
    return dw_sys_now_ms(NULL);
}

static void dw_sys_wrap_rest(void *ctx, uint64_t millis) {
    disk_watch_wrap_t *wrap = ctx;
    uint64_t left = millis;
    while (left > 0u && !wrap->walk_aborted) {
        uint64_t chunk = left > DW_SYS_REST_CHUNK_MS ? DW_SYS_REST_CHUNK_MS : left;
        dw_sys_rest_ms(NULL, chunk);
        left -= chunk;
        if (wrap->tick_ops != NULL && !wrap->tick_ops->on_tick(wrap->tick_ctx)) {
            wrap->walk_aborted = true;
            return;
        }
    }
}

static bool dw_sys_join_path(char *out, size_t cap, const disk_watch_measure_req_t *req) {
    size_t root_len = req->root->path_len;
    if (root_len + 1u + req->name_len + 1u > cap) {
        return false;
    }
    memcpy(out, req->root->path, root_len);
    out[root_len] = '/';
    memcpy(out + root_len + 1u, req->name, req->name_len);
    out[root_len + 1u + req->name_len] = '\0';
    return true;
}

static void dw_sys_init_wrap(disk_watch_wrap_t *wrap, const disk_watch_measure_req_t *req) {
    wrap->tick_ops = req->tick_ops;
    wrap->tick_ctx = req->tick_ctx;
    wrap->walk_start_ms = 0u;
    wrap->walk_limit_ms = req->limit_ms;
    wrap->walk_started = false;
    wrap->walk_aborted = false;
}

uint32_t disk_watch_sys_pressure(void *ctx) {
    char text[DW_SYS_PSI_BYTES];
    (void)ctx;
    int descriptor = open("/proc/pressure/io", O_RDONLY | DW_SYS_O_CLOEXEC);
    if (descriptor < 0) {
        return 0u;
    }
    ssize_t got = read(descriptor, text, sizeof text);
    (void)close(descriptor);
    if (got <= 0) {
        return 0u;
    }
    return disk_pace_parse_pressure_avg60(text, (size_t)got);
}

disk_watch_pressure_fn disk_watch_sys_brake(uint32_t pressure_high) {
    return pressure_high > 0u ? disk_watch_sys_pressure : disk_walk_sys_real.pressure;
}

static bool dw_sys_measure_folder(void *ctx, const disk_watch_measure_req_t *req, disk_result_t *result) {
    disk_watch_sys_ctx_t *sys = ctx;
    struct stat facts;
    int32_t dir_fd = dw_sys_open_root(sys, req->root, &facts);
    if (dir_fd < 0) {
        return false;
    }
    (void)close(dir_fd);
    if ((uint64_t)facts.st_dev != req->root_dev || !dw_sys_join_path(sys->path_buf, sizeof sys->path_buf, req)) {
        return false;
    }
    dw_sys_init_wrap(&sys->wrap, req);
    uint32_t pressure_high = req->tick_ctx != NULL ? req->tick_ctx->active_pressure_high : 0u;
    disk_walk_sys_t walk_sys = {dw_sys_wrap_now, dw_sys_wrap_rest, disk_watch_sys_brake(pressure_high)};
    disk_walk_cfg_t cfg = {sys->room, &walk_sys, &sys->wrap, req->limit_ms};
    disk_walk_measure_high(&cfg, sys->path_buf, result, pressure_high);
    return !sys->wrap.walk_aborted;
}

const disk_watch_ops_t disk_watch_ops_real = {
    dw_sys_now_ms,
    dw_sys_rest_ms,
    dw_sys_check_out,
    dw_sys_write_all,
    dw_sys_root_stat,
    dw_sys_list_folders,
    dw_sys_measure_folder,
};

static void dw_sys_noop_sigpipe(int signum) {
    (void)signum;
}

void disk_watch_ignore_sigpipe(void) {
    (void)signal(SIGPIPE, dw_sys_noop_sigpipe);
}
