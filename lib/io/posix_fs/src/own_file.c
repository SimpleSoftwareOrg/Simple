#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "lib/io/posix_fs/own_file.h"

static int64_t posix_fs_own_checked(int32_t file) {
    struct stat found;
    if (file < 0) {
        return -(int64_t)errno;
    }
    if (fstat(file, &found) == 0 && S_ISREG(found.st_mode) && found.st_uid == geteuid()) {
        return file;
    }
    (void)close(file);
    return -(int64_t)EPERM;
}

static int64_t posix_fs_own_openat(void *context, int32_t folder, const char *name, posix_fs_open_kind_t kind) {
    (void)context;
    if (kind == POSIX_FS_OPEN_READ) {
        return posix_fs_own_checked(openat(folder, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_NOCTTY | O_CLOEXEC));
    }
    if (kind == POSIX_FS_OPEN_TEMP) {
        return posix_fs_own_checked(openat(folder, name, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, (mode_t)(S_IRUSR | S_IWUSR)));
    }
    return -(int64_t)EPERM;
}

posix_fs_sys_t posix_fs_own_sys(void) {
    posix_fs_sys_t sys = posix_fs_sys_libc;
    sys.openat = posix_fs_own_openat;
    return sys;
}
