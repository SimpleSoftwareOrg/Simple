#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#include "lib/drv/root/src/root_production.h"
#include "lib/drv/rootkeys/rootkeys.h"
#include "lib/drv/rootserve/rootserve.h"

enum { KEYDIR_MODE = 0700, KEYDIR_OTHERS = 0077 };

static const char BOOK_SUFFIX[] = "/keys.book";
static const char LEFTOVER[] = POSIX_FS_TEMP_PREFIX "keys.book" POSIX_FS_TEMP_SUFFIX;

int64_t root_mkdir_refused(void *context, const char *path, uint32_t mode) {
    (void)context;
    (void)path;
    (void)mode;
    return -1;
}

bool root_keydir_private(const struct stat *found, uint32_t user) {
    return S_ISDIR(found->st_mode) && found->st_uid == user && (found->st_mode & KEYDIR_OTHERS) == 0;
}

static bool opened_is_private(const root_keydir *keydir, const char *path) {
    posix_fs_lstat_info named;
    struct stat opened;
    if (posix_fs_lstat(path, &named) != POSIX_FS_LSTAT_NOT_REGULAR) return false;
    return fstat(keydir->files.dir_fd, &opened) == 0 && root_keydir_private(&opened, geteuid());
}

bool root_keybook_private(posix_fs_lstat_rc looked, const posix_fs_lstat_info *found, uint32_t user) {
    if (looked == POSIX_FS_LSTAT_MISSING) return true;
    return looked == POSIX_FS_LSTAT_REGULAR && found->owner_uid == user && (found->mode & KEYDIR_OTHERS) == 0;
}

static bool book_is_private(root_keydir *keydir, const char *path) {
    posix_fs_lstat_info found;
    if (!root_path_with(keydir->book, path, BOOK_SUFFIX)) return false;
    return root_keybook_private(posix_fs_lstat(keydir->book, &found), &found, geteuid());
}

static bool opened_is_alone(const root_keydir *keydir) {
    return flock(keydir->files.dir_fd, LOCK_EX | LOCK_NB) == 0;
}

static bool entry_removed(const root_keydir *keydir, const char *name) {
    int64_t result = -EINTR;
    while (result == -EINTR) result = keydir->sys.unlinkat(NULL, keydir->files.dir_fd, name);
    return result >= 0 || result == -ENOENT;
}

static bool contents_are_good(root_keydir *keydir, const char *path) {
    const bool is_private = book_is_private(keydir, path);
    return entry_removed(keydir, is_private ? LEFTOVER : root_keys_new_file.ptr) && is_private;
}

bool root_keydir_open(root_keydir *keydir, const posix_fs_sys_t *sys, const char *path) {
    posix_fs_close(&keydir->files);
    keydir->sys = *sys;
    keydir->sys.mkdir = root_mkdir_refused;
    if (posix_fs_open(&keydir->files, &keydir->sys, NULL, (posix_fs_dir_t){path, KEYDIR_MODE}) != PORTS_KFS_OK) return false;
    if (opened_is_private(keydir, path) && opened_is_alone(keydir) && contents_are_good(keydir, path)) return true;
    posix_fs_close(&keydir->files);
    return false;
}
