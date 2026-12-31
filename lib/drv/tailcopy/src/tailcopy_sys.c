#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "lib/base/core/bytes.h"
#include "lib/base/core/narrow.h"
#include "lib/base/core/units.h"
#include "lib/drv/tailcopy/src/tailcopy_internal.h"
#include "lib/drv/tailcopy/tailcopy.h"

extern int32_t openat(int32_t above, const char *path, int32_t flags, ...);
extern int32_t mkdirat(int32_t above, const char *path, mode_t mode);
extern int32_t unlinkat(int32_t above, const char *path, int32_t flags);
extern DIR *fdopendir(int32_t folder);
extern int64_t syscall(int64_t number, ...);
extern ssize_t pread(int32_t file, void *buf, size_t count, off_t offset);
extern ssize_t pwrite(int32_t file, const void *buf, size_t count, off_t offset);

enum {
    SYS_AT_SYMLINK_NOFOLLOW = 0x100,
    SYS_AT_EMPTY_PATH = 0x1000,
    SYS_STATX_BASIC = 0x07ff,
    SYS_STATX_SIZE = 256,
    SYS_OPEN_DIR = O_RDONLY | __O_DIRECTORY | __O_NOFOLLOW | __O_CLOEXEC,
    SYS_OPEN_READ = O_RDONLY | __O_NOFOLLOW | O_NONBLOCK | O_NOCTTY | __O_CLOEXEC,
    SYS_OPEN_APPEND = O_WRONLY | O_CREAT | __O_NOFOLLOW | O_NOCTTY | __O_CLOEXEC,
    SYS_DIR_MODE = 0700,
    SYS_FILE_MODE = 0600,
    SYS_PART_MAX = 255
};

typedef struct tailcopy_statx_time { int64_t seconds; uint32_t nanos; int32_t reserved; } tailcopy_statx_time;

typedef struct tailcopy_statx {
    uint32_t mask, block_size;
    uint64_t attributes;
    uint32_t links, owner, group;
    uint16_t mode, spare_mode;
    uint64_t number, size, blocks, attributes_mask;
    tailcopy_statx_time accessed, born, status_changed, modified;
    uint32_t device_major, device_minor, host_major, host_minor;
    uint64_t mount_id;
    uint32_t memory_align, offset_align;
    uint64_t reserved[12];
} tailcopy_statx;

_Static_assert(sizeof(tailcopy_statx) == SYS_STATX_SIZE, "statx size mismatch");

__attribute__((noinline)) static int64_t tailcopy_stat_at(int32_t dir, const char *name, int32_t flags, tailcopy_mark *mark) {
    tailcopy_statx status = {0};
    if (syscall(SYS_statx, dir, name, flags, SYS_STATX_BASIC, &status) != 0) return -(int64_t)errno;
    mark->size = status.size;
    mark->number = status.number;
    mark->device = ((uint64_t)status.host_major << CORE_BITS_OF_32) | status.host_minor;
    mark->plain = S_ISREG(status.mode);
    return 0;
}

static bool tailcopy_part_cstr(core_str_t part, char out[SYS_PART_MAX + 1u]) {
    if (part.len == 0u || part.len > SYS_PART_MAX || tailcopy_part_dots(part)) return false;
    memcpy(out, part.ptr, part.len);
    out[part.len] = '\0';
    return true;
}

static void tailcopy_close_if(int32_t dir, int32_t root) {
    if (dir >= 0 && dir != root) (void)close(dir);
}

__attribute__((noinline)) static int32_t tailcopy_step_part(int32_t dir, core_str_t head, bool create) {
    char part[SYS_PART_MAX + 1u];
    int32_t next;
    if (!tailcopy_part_cstr(head, part)) return -EINVAL;
    next = openat(dir, part, SYS_OPEN_DIR);
    if (next >= 0 || !create || errno != ENOENT) return next >= 0 ? next : -errno;
    if (mkdirat(dir, part, SYS_DIR_MODE) != 0 && errno != EEXIST) return -errno;
    next = openat(dir, part, SYS_OPEN_DIR);
    return next >= 0 ? next : -errno;
}

__attribute__((noinline)) static int32_t tailcopy_walk_parent(const tailcopy_spot *spot, bool create, char leaf[SYS_PART_MAX + 1u]) {
    core_str_t rest = spot->path;
    core_str_t head;
    core_str_t tail;
    int32_t dir = spot->folder;
    while (core_str_split_once(rest, core_str_from_cstr("/"), &head, &tail)) {
        int32_t next = tailcopy_step_part(dir, head, create);
        tailcopy_close_if(dir, spot->folder);
        if (next < 0) return next;
        dir = next;
        rest = tail;
    }
    if (tailcopy_part_cstr(rest, leaf)) return dir;
    tailcopy_close_if(dir, spot->folder);
    return -EINVAL;
}

static int64_t tailcopy_sys_see(void *context, const tailcopy_spot *spot, tailcopy_mark *mark) {
    char leaf[SYS_PART_MAX + 1u];
    int32_t dir;
    int64_t ans;
    (void)context;
    if (spot->folder < 0) return -EBADF;
    if (spot->path.len == 0u) return tailcopy_stat_at(spot->folder, "", SYS_AT_EMPTY_PATH, mark);
    dir = tailcopy_walk_parent(spot, false, leaf);
    if (dir < 0) return dir;
    ans = tailcopy_stat_at(dir, leaf, SYS_AT_SYMLINK_NOFOLLOW, mark);
    tailcopy_close_if(dir, spot->folder);
    return ans;
}

static int64_t tailcopy_pread_all(int32_t file, const tailcopy_piece *piece) {
    uint32_t done = 0;
    while (done < piece->count) {
        uint32_t left = piece->count - done;
        ssize_t got = pread(file, piece->bytes + done, left, (off_t)(piece->place + done));
        if (got < 0 && errno == EINTR) continue;
        if (got < 0) return -(int64_t)errno;
        if (got == 0) break;
        if (got > left) return -EIO;
        done += got & UINT32_MAX;
    }
    return done;
}

static int32_t tailcopy_open_leaf(const tailcopy_spot *spot, bool create, int32_t flags, mode_t mode) {
    char leaf[SYS_PART_MAX + 1u];
    int32_t dir = tailcopy_walk_parent(spot, create, leaf);
    int32_t file;
    if (dir < 0) return dir;
    file = openat(dir, leaf, flags, mode);
    tailcopy_close_if(dir, spot->folder);
    return file >= 0 ? file : -errno;
}

static int64_t tailcopy_sys_read(void *context, const tailcopy_spot *spot, const tailcopy_piece *piece) {
    int32_t file = tailcopy_open_leaf(spot, false, SYS_OPEN_READ, 0);
    int64_t ans;
    (void)context;
    if (file < 0) return file;
    ans = tailcopy_pread_all(file, piece);
    (void)close(file);
    return ans;
}

static int64_t tailcopy_pwrite_step(int32_t file, const tailcopy_piece *piece, uint32_t done) {
    uint32_t left = piece->count - done;
    ssize_t put = pwrite(file, piece->bytes + done, left, (off_t)(piece->place + done));
    if (put < 0) return errno == EINTR ? 0 : -(int64_t)errno;
    return put == 0 || put > left ? -EIO : put;
}

static int64_t tailcopy_pwrite_all(int32_t file, const tailcopy_piece *piece) {
    tailcopy_mark mark = {0};
    uint32_t done = 0;
    int64_t ans = tailcopy_stat_at(file, "", SYS_AT_EMPTY_PATH, &mark);
    if (ans < 0 || !mark.plain) return ans < 0 ? ans : -ELOOP;
    if (mark.size != piece->place) return -EINVAL;
    while (done < piece->count) {
        int64_t put = tailcopy_pwrite_step(file, piece, done);
        if (put < 0) return put;
        if (put > piece->count - done) return -EIO;
        done += put & UINT32_MAX;
    }
    return done;
}

static int64_t tailcopy_sys_append(void *context, const tailcopy_spot *spot, const tailcopy_piece *piece) {
    int32_t file = tailcopy_open_leaf(spot, true, SYS_OPEN_APPEND, SYS_FILE_MODE);
    int64_t ans;
    (void)context;
    if (file < 0) return file;
    ans = tailcopy_pwrite_all(file, piece);
    (void)close(file);
    return ans;
}

__attribute__((noinline)) static int64_t tailcopy_sync_dirs(const tailcopy_spot *spot) {
    core_str_t rest = spot->path;
    core_str_t head;
    core_str_t tail;
    int32_t dir = spot->folder;
    if (fsync(dir) != 0) return -(int64_t)errno;
    while (core_str_split_once(rest, core_str_from_cstr("/"), &head, &tail)) {
        int32_t next = tailcopy_step_part(dir, head, false);
        tailcopy_close_if(dir, spot->folder);
        if (next < 0) return next;
        dir = next;
        if (fsync(dir) != 0) {
            (void)close(dir);
            return -(int64_t)errno;
        }
        rest = tail;
    }
    tailcopy_close_if(dir, spot->folder);
    return 0;
}

static int64_t tailcopy_sys_sync(void *context, const tailcopy_spot *spot, bool fresh) {
    int32_t file = tailcopy_open_leaf(spot, false, SYS_OPEN_READ, 0);
    int64_t ans = 0;
    (void)context;
    if (file < 0) return file;
    if (fsync(file) != 0) ans = -(int64_t)errno;
    (void)close(file);
    return ans == 0 && fresh ? tailcopy_sync_dirs(spot) : ans;
}

static int64_t tailcopy_sys_remove(void *context, const tailcopy_spot *spot) {
    tailcopy_mark mark = {0};
    char leaf[SYS_PART_MAX + 1u];
    int32_t dir = tailcopy_walk_parent(spot, false, leaf);
    int64_t ans;
    (void)context;
    if (dir < 0) return dir;
    ans = tailcopy_stat_at(dir, leaf, SYS_AT_SYMLINK_NOFOLLOW, &mark);
    if (ans == 0 && !mark.plain) ans = -ELOOP;
    else if (ans == 0 && (unlinkat(dir, leaf, 0) != 0 || fsync(dir) != 0)) ans = -(int64_t)errno;
    tailcopy_close_if(dir, spot->folder);
    return ans;
}

static uint32_t tailcopy_parse_suffix(const char *name, const char *leaf, size_t leaf_len) {
    uint64_t val = 0;
    size_t idx = leaf_len + 1u;
    unsigned char byte;
    if (strncmp(name, leaf, leaf_len) != 0 || name[leaf_len] != '~') return 0;
    byte = (unsigned char)name[idx];
    if (byte < '1' || byte > '9') return 0;
    while (byte >= '0' && byte <= '9') {
        val = val * CORE_DECIMAL_BASE + (byte - (unsigned char)'0');
        if (val > UINT32_MAX) return 0;
        idx++;
        byte = (unsigned char)name[idx];
    }
    uint32_t out = 0;
    return byte == '\0' && core_narrow_u32(val, &out) ? out : 0;
}

static void tailcopy_bump_found(uint32_t found[2], uint32_t num) {
    if (num > found[0]) {
        found[1] = found[0];
        found[0] = num;
    } else if (num > found[1] && num < found[0]) {
        found[1] = num;
    }
}

__attribute__((noinline)) static int64_t tailcopy_scan_opened(int32_t opened, const char *leaf, uint32_t found[2]) {
    DIR *listing = fdopendir(opened);
    size_t leaf_len = strlen(leaf);
    struct dirent *entry;
    if (listing == NULL) {
        (void)close(opened);
        return -(int64_t)errno;
    }
    for (entry = readdir(listing); entry != NULL; entry = readdir(listing)) {
        tailcopy_mark mark = {0};
        uint32_t num = tailcopy_parse_suffix(entry->d_name, leaf, leaf_len);
        if (num != 0u && tailcopy_stat_at(opened, entry->d_name, SYS_AT_SYMLINK_NOFOLLOW, &mark) == 0 && mark.plain) {
            tailcopy_bump_found(found, num);
        }
    }
    (void)closedir(listing);
    return 0;
}

static int64_t tailcopy_sys_newest(void *context, const tailcopy_spot *spot, uint32_t found[2]) {
    char leaf[SYS_PART_MAX + 1u];
    int32_t dir;
    int32_t opened;
    (void)context;
    found[0] = 0;
    found[1] = 0;
    dir = tailcopy_walk_parent(spot, false, leaf);
    if (dir == -ENOENT || dir < 0) return dir == -ENOENT ? 0 : dir;
    opened = openat(dir, ".", SYS_OPEN_DIR);
    tailcopy_close_if(dir, spot->folder);
    return opened < 0 ? -(int64_t)errno : tailcopy_scan_opened(opened, leaf, found);
}

static bool tailcopy_same_mark(const tailcopy_mark *first, const tailcopy_mark *second) {
    return first->number == second->number && first->device == second->device;
}

enum { WALK_AT_OUTER = 1, WALK_AT_TOP = 2 };

static int64_t tailcopy_walk_step(int32_t *cur, tailcopy_mark *prev, const tailcopy_mark *outer) {
    tailcopy_mark now = {0};
    int32_t parent;
    int64_t ans = tailcopy_stat_at(*cur, "", SYS_AT_EMPTY_PATH, &now);
    if (ans < 0) return ans;
    if (tailcopy_same_mark(&now, outer)) return WALK_AT_OUTER;
    if (prev->number != 0u && tailcopy_same_mark(&now, prev)) return WALK_AT_TOP;
    *prev = now;
    parent = openat(*cur, "..", SYS_OPEN_DIR);
    (void)close(*cur);
    *cur = parent;
    return parent < 0 ? -(int64_t)errno : 0;
}

__attribute__((noinline)) static int64_t tailcopy_walk_up(int32_t cur, const tailcopy_mark *outer) {
    tailcopy_mark prev = {0};
    int64_t ans = 0;
    while (ans == 0) ans = tailcopy_walk_step(&cur, &prev, outer);
    if (cur >= 0) (void)close(cur);
    return ans == WALK_AT_TOP ? 0 : ans;
}

static int64_t tailcopy_sys_inside(void *context, int32_t inner, int32_t outer) {
    tailcopy_mark outer_mark = {0};
    int32_t cur;
    int64_t ans;
    (void)context;
    ans = tailcopy_stat_at(outer, "", SYS_AT_EMPTY_PATH, &outer_mark);
    if (ans < 0) return ans;
    cur = openat(inner, ".", SYS_OPEN_DIR);
    return cur < 0 ? -(int64_t)errno : tailcopy_walk_up(cur, &outer_mark);
}

const tailcopy_sys tailcopy_sys_libc = {
    .see = tailcopy_sys_see, .read = tailcopy_sys_read, .append = tailcopy_sys_append, .sync = tailcopy_sys_sync,
    .remove = tailcopy_sys_remove, .newest = tailcopy_sys_newest, .inside = tailcopy_sys_inside,
};
