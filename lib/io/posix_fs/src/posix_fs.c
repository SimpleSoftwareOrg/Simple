#define _POSIX_C_SOURCE 200809L
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "lib/io/posix_fs/src/ops_at.h"

enum { SEAM_ENTRIES = 18u, DIR_FLAGS = O_RDONLY | O_DIRECTORY | O_CLOEXEC };
_Static_assert(sizeof(posix_fs_sys_t) == SEAM_ENTRIES * sizeof(void (*)(void)), "seam table is 18 pointers");

static int64_t neg(int64_t r) { return r < 0 ? -(int64_t)errno : r; }
static int64_t sys_open_dir(void *c, const char *p) { (void)c; return neg(open(p, DIR_FLAGS)); }
static int64_t sys_mkdir(void *c, const char *path, unsigned mode) { (void)c; return neg(mkdir(path, (mode_t)mode)); }
static int64_t sys_read(void *c, int fd, void *buf, size_t len) { (void)c; return neg(read(fd, buf, len)); }
static int64_t sys_write(void *c, int fd, const void *buf, size_t len) { (void)c; return neg(write(fd, buf, len)); }
static int64_t sys_ftruncate(void *c, int fd, uint64_t len) { (void)c; return neg(ftruncate(fd, (off_t)len)); }
static int64_t sys_fchmod(void *c, int fd, unsigned mode) { (void)c; return neg(fchmod(fd, (mode_t)mode)); }
static int64_t sys_fsync(void *c, int fd) { (void)c; return neg(fsync(fd)); }
static int64_t sys_unlinkat(void *c, int dir_fd, const char *name) { (void)c; return neg(unlinkat(dir_fd, name, 0)); }
static int64_t sys_close(void *c, int fd) { (void)c; return neg(close(fd)); }
static void sys_dir_end(void *c, void *it) { DIR *dir = it; (void)c; (void)closedir(dir); }
static int64_t sys_renameat(void *c, int dir_fd, const char *from, const char *to) {
    (void)c;
    return neg(renameat(dir_fd, from, dir_fd, to));
}

static int64_t sys_openat(void *c, int dir_fd, const char *name, posix_fs_open_kind_t kind) {
    static const int flags[] = {
        O_RDONLY | O_CLOEXEC,
        O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC,
        O_WRONLY | O_APPEND | O_CREAT | O_EXCL | O_CLOEXEC,
        O_WRONLY | O_APPEND | O_CLOEXEC,
    };
    (void)c;
    return neg(openat(dir_fd, name, flags[kind], (mode_t)(S_IRUSR | S_IWUSR)));
}

static int64_t sys_fsize(void *c, int fd) {
    struct stat st;
    (void)c;
    return neg(fstat(fd, &st) < 0 ? -1 : (int64_t)st.st_size);
}

static int64_t sys_stat_size(void *c, int dir_fd, const char *name) {
    struct stat st;
    (void)c;
    return neg(fstatat(dir_fd, name, &st, AT_SYMLINK_NOFOLLOW) < 0 ? -1 : (int64_t)st.st_size);
}

static int64_t sys_statvfs(void *c, int dir_fd, uint64_t *avail, uint64_t *frsize) {
    struct statvfs sv;
    (void)c;
    if (fstatvfs(dir_fd, &sv) < 0) {
        return -(int64_t)errno;
    }
    *avail = (uint64_t)sv.f_bavail;
    *frsize = (uint64_t)sv.f_frsize;
    return 0;
}

static int64_t sys_dir_begin(void *c, int dir_fd, void **it) {
    (void)c;
    int fd = openat(dir_fd, ".", DIR_FLAGS);
    if (fd < 0) return -(int64_t)errno;
    DIR *d = fdopendir(fd);
    if (d == NULL) {
        int e = errno;
        (void)close(fd);
        return -(int64_t)e;
    }
    *it = d;
    return 0;
}

static int64_t sys_dir_next(void *c, void *it, char *name) {
    DIR *dir = it;
    struct dirent *e;
    (void)c;
    errno = 0;
    e = readdir(dir);
    if (e == NULL) {
        return -(int64_t)errno;
    }
    memcpy(name, e->d_name, strlen(e->d_name) + 1u);
    return 1;
}

const posix_fs_sys_t posix_fs_sys_libc = {
    sys_open_dir, sys_mkdir, sys_openat, sys_read, sys_write, sys_fsize, sys_stat_size, sys_ftruncate, sys_fchmod,
    sys_fsync, sys_renameat, sys_unlinkat, sys_statvfs, sys_dir_begin, sys_dir_next, sys_dir_end, sys_close,
    posix_fs_sys_pread,
};

int64_t posix_fs_libc_fsync(int32_t descriptor) { return sys_fsync(NULL, descriptor); }

ports_kfs_err_t posix_fs_map(int64_t r) {
    return (r == -ENOSPC || r == -EDQUOT || r == -EFBIG) ? PORTS_KFS_E_NO_SPACE : PORTS_KFS_E_IO;
}

int64_t posix_fs_c_openat(const posix_fs_t *f, const char *nm, posix_fs_open_kind_t kind, int *fd) {
    int64_t r;
    do { r = f->sys->openat(f->sys_ctx, f->dir_fd, nm, kind); } while (r == -EINTR);
    return r < 0 || core_narrow_i32(r, fd) ? r : -EBADF;
}

int64_t posix_fs_c_fsize(const posix_fs_t *f, int32_t fd) {
    int64_t r;
    do { r = f->sys->fsize(f->sys_ctx, fd); } while (r == -EINTR);
    return r;
}

int64_t posix_fs_c_fsync(const posix_fs_t *f, int32_t fd) {
    int64_t r;
    do { r = f->sys->fsync(f->sys_ctx, fd); } while (r == -EINTR);
    return r;
}

int64_t posix_fs_c_unlinkat(const posix_fs_t *f, const char *nm) {
    int64_t r;
    do { r = f->sys->unlinkat(f->sys_ctx, f->dir_fd, nm); } while (r == -EINTR);
    return r;
}

void posix_fs_c_take_back(const posix_fs_t *f, const char *nm) {
    while (f->sys->unlinkat(f->sys_ctx, f->dir_fd, nm) == -EINTR) {}
}

void posix_fs_c_close(const posix_fs_t *f, int32_t fd) { (void)f->sys->close(f->sys_ctx, fd); }

static bool name_ok(core_str_t s) {
    if (s.ptr == NULL || s.len < 1u || s.len > PORTS_KFS_NAME_MAX || s.ptr[0] == '.') {
        return false;
    }
    for (size_t i = 0; i < s.len; i++) {
        unsigned char ch = (unsigned char)s.ptr[i];
        if (core_ascii_control(ch) || ch == '/') {
            return false;
        }
    }
    return true;
}

ports_kfs_err_t posix_fs_gate_name(const posix_fs_t *f, core_str_t name, char *nm) {
    if (!name_ok(name)) {
        return PORTS_KFS_E_NAME;
    }
    if (!f->is_open) {
        return PORTS_KFS_E_IO;
    }
    memcpy(nm, name.ptr, name.len);
    nm[name.len] = '\0';
    return PORTS_KFS_OK;
}

static ports_kfs_err_t read_fill(const posix_fs_t *f, int fd, unsigned char *buf, size_t size) {
    size_t got = 0;
    while (got < size) {
        int64_t r;
        do { r = f->sys->read(f->sys_ctx, fd, buf + got, size - got); } while (r == -EINTR);
        if (r <= 0) {
            return posix_fs_map(r);
        }
        if ((uint64_t)r > size - got) {
            return PORTS_KFS_E_IO;
        }
        got += (size_t)r;
    }
    return PORTS_KFS_OK;
}

static ports_kfs_err_t read_all_open(const posix_fs_t *f, int32_t fd, posix_fs_span_t span, size_t *n) {
    int64_t r = posix_fs_c_fsize(f, fd);
    if (r < 0) {
        return posix_fs_map(r);
    }
    if ((uint64_t)r > span.len) {
        *n = (size_t)r;
        return PORTS_KFS_E_TOO_BIG;
    }
    ports_kfs_err_t st = read_fill(f, fd, span.buf, (size_t)r);
    if (st == PORTS_KFS_OK) {
        *n = (size_t)r;
    }
    return st;
}

static ports_kfs_err_t op_read_all(void *c, core_str_t name, void *buf, size_t cap, size_t *n) {
    posix_fs_t *f = c;
    char nm[PORTS_KFS_NAME_MAX + 1u];
    int fd = -1;
    if (f == NULL || n == NULL || (cap > 0u && buf == NULL)) {
        return PORTS_KFS_E_ARG;
    }
    ports_kfs_err_t st = posix_fs_gate_name(f, name, nm);
    if (st != PORTS_KFS_OK) {
        return st;
    }
    int64_t r = posix_fs_c_openat(f, nm, POSIX_FS_OPEN_READ, &fd);
    if (r < 0) {
        return r == -ENOENT ? PORTS_KFS_E_NOT_FOUND : posix_fs_map(r);
    }
    st = read_all_open(f, fd, (posix_fs_span_t){buf, cap}, n);
    posix_fs_c_close(f, fd);
    return st;
}

typedef struct append_t {
    const posix_fs_t *fs;
    const char *name;
    int32_t fd;
    bool created;
} append_t;

typedef struct append_work_t {
    posix_fs_cbytes_t src;
    size_t done;
    uint64_t prev;
} append_work_t;

static ports_kfs_err_t append_fill(const append_t *a, append_work_t *w) {
    int64_t r;
    ports_kfs_err_t st;
    if (w->src.len > 0u) {
        r = posix_fs_c_fsize(a->fs, a->fd);
        if (r < 0) {
            return posix_fs_map(r);
        }
        w->prev = (uint64_t)r;
        st = posix_fs_write_all(a->fs, a->fd, w->src, &w->done);
        if (st != PORTS_KFS_OK) {
            return st;
        }
    }
    r = posix_fs_c_fsync(a->fs, a->fd);
    if (r >= 0 && a->created) {
        r = posix_fs_c_fsync(a->fs, a->fs->dir_fd);
    }
    return r < 0 ? posix_fs_map(r) : PORTS_KFS_OK;
}

static int64_t append_open(append_t *a) {
    int64_t r = posix_fs_c_openat(a->fs, a->name, POSIX_FS_OPEN_APPEND_NEW, &a->fd);
    a->created = r != -EEXIST;
    return a->created ? r : posix_fs_c_openat(a->fs, a->name, POSIX_FS_OPEN_APPEND, &a->fd);
}

static ports_kfs_err_t append_or_roll_back(const append_t *a, const void *p, size_t n) {
    append_work_t w = {{p, n}, 0u, 0u};
    int64_t r;
    ports_kfs_err_t st = append_fill(a, &w);
    if (st == PORTS_KFS_OK || w.done == 0u) {
        return st;
    }
    do { r = a->fs->sys->ftruncate(a->fs->sys_ctx, a->fd, w.prev); } while (r == -EINTR);
    return r < 0 ? PORTS_KFS_E_IO : st;
}

static ports_kfs_err_t append_to(const posix_fs_t *f, const char *nm, const void *p, size_t n) {
    append_t a = {f, nm, -1, false};
    ports_kfs_err_t st;
    int64_t r = append_open(&a);
    if (r < 0) {
        return posix_fs_map(r);
    }
    st = append_or_roll_back(&a, p, n);
    posix_fs_c_close(f, a.fd);
    if (st != PORTS_KFS_OK && a.created) {
        posix_fs_c_take_back(f, nm);
    }
    return st;
}

static ports_kfs_err_t op_append(void *c, core_str_t name, const void *p, size_t n) {
    const posix_fs_t *f = c;
    char nm[PORTS_KFS_NAME_MAX + 1u];
    ports_kfs_err_t st;
    if (f == NULL || (n > 0u && p == NULL) || n > POSIX_FS_MAX_SIZE) {
        return PORTS_KFS_E_ARG;
    }
    st = posix_fs_gate_name(f, name, nm);
    return st == PORTS_KFS_OK ? append_to(f, nm, p, n) : st;
}

static bool name_gt(const char *a, size_t alen, const char *b, size_t blen) {
    for (size_t i = 0; i < alen && i < blen; i++) {
        unsigned char x = (unsigned char)a[i], y = (unsigned char)b[i];
        if (x > y) {
            return true;
        }
        if (x < y) {
            return false;
        }
    }
    return alen > blen;
}

typedef struct list_out_t {
    ports_kfs_dirent_t *entries;
    uint32_t cap;
    uint32_t count;
    uint64_t total;
} list_out_t;

static void list_insert(list_out_t *out, core_str_t entry) {
    uint32_t i = out->count;
    if (i == out->cap) {
        i -= 1u;
        if (!name_gt(out->entries[i].name, out->entries[i].name_len, entry.ptr, entry.len)) {
            return;
        }
    } else {
        out->count += 1u;
    }
    for (; i > 0u && name_gt(out->entries[i - 1u].name, out->entries[i - 1u].name_len, entry.ptr, entry.len); i--) {
        out->entries[i] = out->entries[i - 1u];
    }
    memcpy(out->entries[i].name, entry.ptr, entry.len);
    out->entries[i].name[entry.len] = '\0';
    out->entries[i].name_len = core_at_most_u8(entry.len, PORTS_KFS_NAME_MAX);
}

static int64_t list_next(const posix_fs_t *f, void *it, char *nm) {
    int64_t r;
    do { r = f->sys->dir_next(f->sys_ctx, it, nm); } while (r == -EINTR);
    return r;
}

static void list_consider(const char *nm, core_str_t after, list_out_t *out) {
    size_t len = strlen(nm);
    if (name_ok((core_str_t){nm, len}) && name_gt(nm, len, after.ptr, after.len)) {
        out->total += 1u;
        list_insert(out, (core_str_t){nm, len});
    }
}

static ports_kfs_err_t list_scan(const posix_fs_t *f, core_str_t after, list_out_t *out) {
    char nm[POSIX_FS_NAME_BUF];
    void *it = NULL;
    int64_t r;
    do { r = f->sys->dir_begin(f->sys_ctx, f->dir_fd, &it); } while (r == -EINTR);
    if (r < 0) {
        return posix_fs_map(r);
    }
    for (;;) {
        r = list_next(f, it, nm);
        if (r <= 0) {
            break;
        }
        list_consider(nm, after, out);
    }
    f->sys->dir_end(f->sys_ctx, it);
    return r < 0 ? posix_fs_map(r) : PORTS_KFS_OK;
}

static ports_kfs_err_t list_stat_entries(const posix_fs_t *f, list_out_t *out) {
    for (uint32_t i = 0; i < out->count; i++) {
        int64_t r;
        do { r = f->sys->stat_size(f->sys_ctx, f->dir_fd, out->entries[i].name); } while (r == -EINTR);
        if (r < 0) {
            return posix_fs_map(r);
        }
        out->entries[i].size = (uint64_t)r;
    }
    return PORTS_KFS_OK;
}

static bool list_args_ok(const void *c, core_str_t after, uint32_t cap, bool ptrs_ok) {
    return c != NULL && ptrs_ok && cap > 0u && (after.len == 0u || after.ptr != NULL);
}

static ports_kfs_err_t op_list(void *c, core_str_t after, ports_kfs_dirent_t *out, uint32_t cap, uint32_t *n,
                               bool *more) {
    posix_fs_t *f = c;
    if (!list_args_ok(c, after, cap, out != NULL && n != NULL && more != NULL)) {
        return PORTS_KFS_E_ARG;
    }
    if (!f->is_open) {
        return PORTS_KFS_E_IO;
    }
    list_out_t list = {out, cap, 0u, 0u};
    ports_kfs_err_t st = list_scan(f, after, &list);
    if (st == PORTS_KFS_OK) {
        st = list_stat_entries(f, &list);
    }
    if (st == PORTS_KFS_OK) {
        *n = list.count;
        *more = list.total > cap;
    }
    return st;
}

static ports_kfs_err_t op_remove(void *c, core_str_t name) {
    posix_fs_t *f = c;
    char nm[PORTS_KFS_NAME_MAX + 1u];
    ports_kfs_err_t st;
    int64_t r;
    if (f == NULL) {
        return PORTS_KFS_E_ARG;
    }
    st = posix_fs_gate_name(f, name, nm);
    if (st != PORTS_KFS_OK) {
        return st;
    }
    r = posix_fs_c_unlinkat(f, nm);
    if (r < 0) {
        return r == -ENOENT ? PORTS_KFS_E_NOT_FOUND : posix_fs_map(r);
    }
    r = posix_fs_c_fsync(f, f->dir_fd);
    return r < 0 ? posix_fs_map(r) : PORTS_KFS_OK;
}

static ports_kfs_err_t op_free_bytes(void *c, uint64_t *out) {
    posix_fs_t *f = c;
    uint64_t avail;
    uint64_t frsize;
    int64_t r;
    if (f == NULL || out == NULL) {
        return PORTS_KFS_E_ARG;
    }
    if (!f->is_open) {
        return PORTS_KFS_E_IO;
    }
    do { r = f->sys->statvfs(f->sys_ctx, f->dir_fd, &avail, &frsize); } while (r == -EINTR);
    if (r < 0) {
        return posix_fs_map(r);
    }
    *out = frsize == 0u ? 0u : (avail > UINT64_MAX / frsize ? UINT64_MAX : avail * frsize);
    return PORTS_KFS_OK;
}

const ports_kfs_ops_t posix_fs_ops = {
    op_read_all, posix_fs_op_read_at, posix_fs_op_truncate, posix_fs_op_replace, op_append, op_list, op_remove,
    op_free_bytes};

static bool sys_file_calls_complete(const posix_fs_sys_t *sys) {
    return sys->open_dir != NULL && sys->mkdir != NULL && sys->openat != NULL && sys->read != NULL &&
           sys->write != NULL && sys->fsize != NULL && sys->stat_size != NULL && sys->ftruncate != NULL &&
           sys->fchmod != NULL;
}

static bool sys_directory_calls_complete(const posix_fs_sys_t *sys) {
    return sys->fsync != NULL && sys->renameat != NULL && sys->unlinkat != NULL && sys->statvfs != NULL &&
           sys->dir_begin != NULL && sys->dir_next != NULL && sys->dir_end != NULL && sys->close != NULL &&
           sys->pread != NULL;
}

static bool sys_complete(const posix_fs_sys_t *sys) {
    return sys_file_calls_complete(sys) && sys_directory_calls_complete(sys);
}

static int64_t open_dir_retry(posix_fs_t *f, const char *dir) {
    int64_t r;
    do { r = f->sys->open_dir(f->sys_ctx, dir); } while (r == -EINTR);
    return r < 0 || core_narrow_i32(r, &f->dir_fd) ? r : -EBADF;
}

static int64_t open_or_create_dir(posix_fs_t *fs, posix_fs_dir_t target) {
    int64_t r = open_dir_retry(fs, target.path);
    if (r == -ENOENT) {
        do { r = fs->sys->mkdir(fs->sys_ctx, target.path, target.mode & POSIX_FS_PERMISSION_BITS); } while (r == -EINTR);
        r = r < 0 ? r : open_dir_retry(fs, target.path);
    }
    return r;
}

ports_kfs_err_t posix_fs_open(posix_fs_t *fs, const posix_fs_sys_t *sys, void *ctx, posix_fs_dir_t target) {
    if (fs == NULL) {
        return PORTS_KFS_E_ARG;
    }
    fs->sys = sys;
    fs->sys_ctx = ctx;
    fs->is_open = false;
    if (sys == NULL || !sys_complete(sys) || target.path == NULL || target.path[0] == '\0') {
        return PORTS_KFS_E_ARG;
    }
    int64_t r = open_or_create_dir(fs, target);
    if (r < 0) {
        return posix_fs_map(r);
    }
    fs->is_open = true;
    return PORTS_KFS_OK;
}

ports_kfs_t posix_fs_port(posix_fs_t *fs) { return (ports_kfs_t){&posix_fs_ops, fs}; }

void posix_fs_close(posix_fs_t *fs) {
    if (fs != NULL && fs->is_open) {
        posix_fs_c_close(fs, fs->dir_fd);
        fs->is_open = false;
    }
}
