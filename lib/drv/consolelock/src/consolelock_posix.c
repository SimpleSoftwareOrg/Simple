#include "lib/drv/consolelock/consolelock.h"
#include "lib/io/posix_fs/posix_fs.h"

static consolelock_stat_rc consolelock_posix_map(posix_fs_lstat_rc status) {
    if (status == POSIX_FS_LSTAT_MISSING) {
        return CONSOLELOCK_STAT_MISSING;
    }
    if (status == POSIX_FS_LSTAT_REGULAR) {
        return CONSOLELOCK_STAT_REGULAR;
    }
    if (status == POSIX_FS_LSTAT_PERM) {
        return CONSOLELOCK_STAT_PERM;
    }
    if (status == POSIX_FS_LSTAT_SYMLINK) {
        return CONSOLELOCK_STAT_SYMLINK;
    }
    if (status == POSIX_FS_LSTAT_NOT_REGULAR) {
        return CONSOLELOCK_STAT_NOT_REGULAR;
    }
    return CONSOLELOCK_STAT_IO;
}

static consolelock_stat_rc consolelock_posix_probe(void *context, const char *path, uint32_t *out_uid) {
    posix_fs_lstat_info info;
    posix_fs_lstat_rc status;
    (void)context;
    if (out_uid == NULL) {
        return CONSOLELOCK_STAT_IO;
    }
    *out_uid = 0u;
    status = posix_fs_lstat(path, &info);
    if (status == POSIX_FS_LSTAT_REGULAR) {
        *out_uid = info.owner_uid;
    }
    return consolelock_posix_map(status);
}

static const consolelock_stat_ops consolelock_posix_ops = {consolelock_posix_probe};

consolelock_stat_port consolelock_posix_stat_port(void) {
    return (consolelock_stat_port){&consolelock_posix_ops, NULL};
}
