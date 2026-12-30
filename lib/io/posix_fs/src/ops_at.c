#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <unistd.h>

#include "lib/io/posix_fs/src/ops_at.h"

int64_t posix_fs_sys_pread(void *ctx, int32_t fd, posix_fs_span_t span, uint64_t offset) {
    ssize_t r;
    (void)ctx;
    r = pread(fd, span.buf, span.len, (off_t)offset);
    return r < 0 ? -(int64_t)errno : (int64_t)r;
}

static ports_kfs_err_t pread_fill(const posix_fs_t *f, int32_t fd, posix_fs_span_t span, uint64_t offset) {
    unsigned char *buf = span.buf;
    size_t done = 0;
    while (done < span.len) {
        posix_fs_span_t rest = {buf + done, span.len - done};
        int64_t r;
        do { r = f->sys->pread(f->sys_ctx, fd, rest, offset + done); } while (r == -EINTR);
        if (r <= 0) {
            return posix_fs_map(r);
        }
        if ((uint64_t)r > span.len - done) {
            return PORTS_KFS_E_IO;
        }
        done += (size_t)r;
    }
    return PORTS_KFS_OK;
}

static ports_kfs_err_t open_existing(const posix_fs_t *f, const char *nm, posix_fs_open_kind_t kind, int *fd) {
    int64_t r = posix_fs_c_openat(f, nm, kind, fd);
    if (r < 0) {
        return r == -ENOENT ? PORTS_KFS_E_NOT_FOUND : posix_fs_map(r);
    }
    return PORTS_KFS_OK;
}

typedef struct read_at_req_t {
    uint64_t offset;
    void *buf;
    size_t cap;
} read_at_req_t;

static ports_kfs_err_t read_at_window(const posix_fs_t *f, int32_t fd, read_at_req_t req, size_t *n) {
    int64_t size = posix_fs_c_fsize(f, fd);
    if (size < 0) {
        return posix_fs_map(size);
    }
    size_t want = req.offset >= (uint64_t)size ? 0u : (size_t)((uint64_t)size - req.offset);
    want = want < req.cap ? want : req.cap;
    ports_kfs_err_t st = pread_fill(f, fd, (posix_fs_span_t){req.buf, want}, req.offset);
    if (st == PORTS_KFS_OK) {
        *n = want;
    }
    return st;
}

ports_kfs_err_t posix_fs_op_read_at(void *ctx, core_str_t name, uint64_t offset, void *buf, size_t cap, size_t *n) {
    const posix_fs_t *f = ctx;
    char nm[PORTS_KFS_NAME_MAX + 1u];
    ports_kfs_err_t st;
    int fd = -1;
    if (f == NULL || n == NULL || (cap > 0u && buf == NULL)) {
        return PORTS_KFS_E_ARG;
    }
    st = posix_fs_gate_name(f, name, nm);
    if (st == PORTS_KFS_OK) {
        st = open_existing(f, nm, POSIX_FS_OPEN_READ, &fd);
    }
    if (st != PORTS_KFS_OK) {
        return st;
    }
    st = read_at_window(f, fd, (read_at_req_t){offset, buf, cap}, n);
    posix_fs_c_close(f, fd);
    return st;
}

static ports_kfs_err_t shrink_sync(const posix_fs_t *f, int32_t fd, uint64_t size) {
    int64_t r;
    do { r = f->sys->ftruncate(f->sys_ctx, fd, size); } while (r == -EINTR);
    if (r < 0) {
        return posix_fs_map(r);
    }
    r = posix_fs_c_fsync(f, fd);
    return r < 0 ? posix_fs_map(r) : PORTS_KFS_OK;
}

static ports_kfs_err_t truncate_open(const posix_fs_t *f, int32_t fd, uint64_t size) {
    int64_t cur = posix_fs_c_fsize(f, fd);
    if (cur < 0) {
        return posix_fs_map(cur);
    }
    return size > (uint64_t)cur ? PORTS_KFS_E_ARG : shrink_sync(f, fd, size);
}

ports_kfs_err_t posix_fs_op_truncate(void *ctx, core_str_t name, uint64_t size) {
    const posix_fs_t *f = ctx;
    char nm[PORTS_KFS_NAME_MAX + 1u];
    ports_kfs_err_t st;
    int fd = -1;
    if (f == NULL) {
        return PORTS_KFS_E_ARG;
    }
    st = posix_fs_gate_name(f, name, nm);
    if (st == PORTS_KFS_OK) {
        st = open_existing(f, nm, POSIX_FS_OPEN_APPEND, &fd);
    }
    if (st != PORTS_KFS_OK) {
        return st;
    }
    st = truncate_open(f, fd, size);
    posix_fs_c_close(f, fd);
    return st;
}
