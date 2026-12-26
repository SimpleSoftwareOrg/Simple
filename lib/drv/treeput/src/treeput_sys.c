#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "lib/drv/treeput/treeput.h"

extern int32_t openat(int32_t above, const char *path, int32_t flags, ...);
extern int32_t mkdirat(int32_t above, const char *path, mode_t mode);
extern int32_t symlinkat(const char *target, int32_t above, const char *path);
extern int32_t renameat(int32_t from, const char *old, int32_t above, const char *path);
extern int32_t unlinkat(int32_t above, const char *path, int32_t flags);
extern int32_t fchmod(int32_t file, mode_t mode);
extern int32_t fchmodat(int32_t above, const char *path, mode_t mode, int32_t flags);
extern DIR *fdopendir(int32_t folder);

enum {
    TREEPUT_OPEN_FOLDER = O_RDONLY | __O_DIRECTORY | __O_NOFOLLOW | __O_CLOEXEC,
    TREEPUT_OPEN_READ = O_RDONLY | O_NONBLOCK | __O_NOFOLLOW | __O_CLOEXEC,
    TREEPUT_OPEN_NEW = O_WRONLY | O_CREAT | O_EXCL | __O_NOFOLLOW | __O_CLOEXEC,
    TREEPUT_THE_LINK_ITSELF = 0x100,
    TREEPUT_REMOVE_FOLDER = 0x200
};

enum { TREEPUT_FOLDER_MODE = 0755, TREEPUT_PLAIN_MODE = 0644, TREEPUT_PROGRAM_MODE = 0755, TREEPUT_OWN_MODE = 0700 };

static int treeput_answer(int result) {
    return result < 0 ? -errno : result;
}

static int treeput_sys_open(void *context, const treeput_place *folder) {
    (void)context;
    return treeput_answer(openat(folder->above, folder->name, TREEPUT_OPEN_FOLDER));
}

static void treeput_sys_close(void *context, int folder) {
    (void)context;
    (void)close(folder);
}

static int treeput_sys_make(void *context, const treeput_place *folder) {
    (void)context;
    return treeput_answer(mkdirat(folder->above, folder->name, TREEPUT_FOLDER_MODE));
}

static int treeput_write_all(int file, core_str_t bytes) {
    size_t used = 0;
    while (used < bytes.len) {
        const ssize_t written = write(file, bytes.ptr + used, bytes.len - used);
        if (written < 0 && errno == EINTR) continue;
        if (written <= 0) return written < 0 ? -errno : -EIO;
        used += (size_t)written;
    }
    return 0;
}

static int treeput_sys_write(void *context, const treeput_place *file, core_str_t bytes, bool executable) {
    const mode_t mode = executable ? TREEPUT_PROGRAM_MODE : TREEPUT_PLAIN_MODE;
    const int opened = openat(file->above, file->name, TREEPUT_OPEN_NEW, mode);
    int answer;
    int closed;
    (void)context;
    if (opened < 0) return -errno;
    answer = treeput_write_all(opened, bytes);
    if (answer == 0) answer = treeput_answer(fchmod(opened, mode));
    closed = treeput_answer(close(opened));
    return answer < 0 ? answer : closed;
}

static int treeput_sys_link(void *context, const treeput_place *link, const char *target) {
    (void)context;
    return treeput_answer(symlinkat(target, link->above, link->name));
}

static int treeput_sys_move(void *context, const treeput_place *from, const treeput_place *target) {
    (void)context;
    return treeput_answer(renameat(from->above, from->name, target->above, target->name));
}

static int treeput_sys_remove(void *context, const treeput_place *place, bool folder) {
    (void)context;
    return treeput_answer(unlinkat(place->above, place->name, folder ? TREEPUT_REMOVE_FOLDER : 0));
}

static int treeput_sys_allow(void *context, const treeput_place *folder) {
    (void)context;
    return treeput_answer(fchmodat(folder->above, folder->name, TREEPUT_OWN_MODE, TREEPUT_THE_LINK_ITSELF));
}

static int64_t treeput_sys_read(void *context, const treeput_place *file, char *bytes, size_t capacity) {
    const int opened = openat(file->above, file->name, TREEPUT_OPEN_READ);
    int64_t length;
    (void)context;
    if (opened < 0) return -errno;
    length = read(opened, bytes, capacity);
    if (length < 0) length = -errno;
    (void)close(opened);
    return length;
}

static bool treeput_is_inner(const struct dirent *entry) {
    return strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0;
}

static int64_t treeput_fill(DIR *listing, char *names, size_t capacity) {
    const struct dirent *entry;
    size_t used = 0;
    errno = 0;
    for (entry = readdir(listing); entry != NULL; entry = readdir(listing)) {
        const size_t length = strlen(entry->d_name) + 1u;
        if (!treeput_is_inner(entry)) continue;
        if (length > capacity - used) break;
        memcpy(names + used, entry->d_name, length);
        used += length;
    }
    return entry == NULL && errno != 0 ? -errno : (int64_t)used;
}

static int64_t treeput_sys_list(void *context, int folder, char *names, size_t capacity) {
    const int opened = openat(folder, ".", TREEPUT_OPEN_FOLDER);
    DIR *listing = opened < 0 ? NULL : fdopendir(opened);
    int64_t length = -errno;
    (void)context;
    if (listing == NULL) {
        if (opened >= 0) (void)close(opened);
        return length;
    }
    length = treeput_fill(listing, names, capacity);
    (void)closedir(listing);
    return length;
}

const treeput_sys treeput_sys_libc = {
    .open = treeput_sys_open,
    .close = treeput_sys_close,
    .make = treeput_sys_make,
    .write = treeput_sys_write,
    .link = treeput_sys_link,
    .move = treeput_sys_move,
    .remove = treeput_sys_remove,
    .allow = treeput_sys_allow,
    .read = treeput_sys_read,
    .list = treeput_sys_list,
};
