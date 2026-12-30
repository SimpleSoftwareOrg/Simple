#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "lib/drv/boxgroup/boxgroup.h"

enum { BOXGROUP_FOLDER_MODE = 0755, BOXGROUP_IS_FOLDER = 4 };

static int64_t boxgroup_answer(int64_t result) {
    return result < 0 ? -(int64_t)errno : result;
}

static int64_t boxgroup_shut(int descriptor, int64_t answer) {
    (void)close(descriptor);
    return answer;
}

static int64_t boxgroup_sys_make(void *ctx, const char *path) {
    (void)ctx;
    return boxgroup_answer(mkdir(path, BOXGROUP_FOLDER_MODE));
}

static int64_t boxgroup_sys_remove(void *ctx, const char *path) {
    (void)ctx;
    return boxgroup_answer(rmdir(path));
}

static int64_t boxgroup_sys_write(void *ctx, const char *path, core_str_t text) {
    int file = open(path, O_WRONLY);
    (void)ctx;
    return file < 0 ? -(int64_t)errno : boxgroup_shut(file, boxgroup_answer(write(file, text.ptr, text.len)));
}

static int64_t boxgroup_sys_read(void *ctx, const char *path, char *bytes, size_t capacity) {
    int file = open(path, O_RDONLY);
    (void)ctx;
    return file < 0 ? -(int64_t)errno : boxgroup_shut(file, boxgroup_answer(read(file, bytes, capacity)));
}

static bool boxgroup_is_inner(const struct dirent *entry) {
    return entry->d_type == BOXGROUP_IS_FOLDER && strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0;
}

static int64_t boxgroup_first_inner(DIR *folder, char *name, size_t capacity) {
    const struct dirent *entry;
    size_t length;
    errno = 0;
    entry = readdir(folder);
    while (entry != NULL && !boxgroup_is_inner(entry)) {
        entry = readdir(folder);
    }
    if (entry == NULL) {
        return -(int64_t)errno;
    }
    length = strlen(entry->d_name);
    if (length >= capacity) {
        return -(int64_t)ENAMETOOLONG;
    }
    memcpy(name, entry->d_name, length + 1u);
    return (int64_t)length;
}

static int64_t boxgroup_sys_list(void *ctx, const char *path, char *name, size_t capacity) {
    DIR *folder = opendir(path);
    int64_t length;
    (void)ctx;
    if (folder == NULL) {
        return -(int64_t)errno;
    }
    length = boxgroup_first_inner(folder, name, capacity);
    (void)closedir(folder);
    return length;
}

const boxgroup_sys boxgroup_sys_libc = {
    boxgroup_sys_make, boxgroup_sys_remove, boxgroup_sys_write, boxgroup_sys_read, boxgroup_sys_list,
};
