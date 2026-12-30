#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <sys/stat.h>

#include "lib/io/posix_fs/posix_fs.h"

enum { MODE_BITS = 07777, LSTAT_TRIES = 16 };

static posix_fs_lstat_rc posix_fs_lstat_errno(int32_t err_code) {
    if (err_code == ENOENT) {
        return POSIX_FS_LSTAT_MISSING;
    }
    if (err_code == EACCES || err_code == EPERM) {
        return POSIX_FS_LSTAT_PERM;
    }
    if (err_code == ELOOP) {
        return POSIX_FS_LSTAT_SYMLINK;
    }
    return POSIX_FS_LSTAT_IO;
}

static posix_fs_lstat_rc posix_fs_lstat_classify(const struct stat *status, posix_fs_lstat_info *out_info) {
    if (S_ISLNK(status->st_mode)) {
        return POSIX_FS_LSTAT_SYMLINK;
    }
    if (!S_ISREG(status->st_mode)) {
        return POSIX_FS_LSTAT_NOT_REGULAR;
    }
    out_info->owner_uid = status->st_uid;
    out_info->mode = status->st_mode & MODE_BITS;
    return POSIX_FS_LSTAT_REGULAR;
}

posix_fs_lstat_rc posix_fs_lstat(const char *path, posix_fs_lstat_info *out_info) {
    struct stat status;
    if (out_info != NULL) {
        out_info->owner_uid = 0u;
        out_info->mode = 0u;
    }
    if (path == NULL || path[0] == '\0' || out_info == NULL) {
        return POSIX_FS_LSTAT_ARG;
    }
    for (uint32_t attempt = 0u; attempt < LSTAT_TRIES; attempt++) {
        if (lstat(path, &status) == 0) {
            return posix_fs_lstat_classify(&status, out_info);
        }
        if (errno != EINTR) {
            return posix_fs_lstat_errno(errno);
        }
    }
    return POSIX_FS_LSTAT_IO;
}
