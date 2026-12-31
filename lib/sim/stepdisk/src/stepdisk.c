#include "lib/sim/stepdisk/stepdisk.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "lib/base/core/str.h"

enum { STEPDISK_FOLDER_MODE = 0700 };

static void comes_now(stepdisk_plan *plan) {
    if (plan->left == 0) return;
    plan->left--;
    if (plan->left == 0 && plan->ops != NULL && plan->ops->call != NULL) plan->ops->call();
}

static int64_t step_size(void *context, int32_t descriptor) {
    stepdisk *disk = context;
    struct stat found;
    comes_now(&disk->step);
    if (fstat(descriptor, &found) != 0) return -(int64_t)errno;
    comes_now(&disk->step);
    return (int64_t)found.st_size + disk->longer;
}

static int64_t step_sync(void *context, int32_t descriptor) {
    stepdisk *disk = context;
    const bool fails = disk->sync.left == 1;
    (void)descriptor;
    comes_now(&disk->sync);
    return fails ? -(int64_t)EIO : 0;
}

bool stepdisk_open(stepdisk *disk) {
    const char *base = getenv("TMPDIR");
    const char *under = base == NULL || base[0] == '\0' ? "." : base;
    int32_t bytes;
    memset(disk, 0, sizeof *disk);
    disk->calls = posix_fs_sys_libc;
    disk->calls.fsize = step_size;
    disk->calls.fsync = step_sync;
    bytes = snprintf(disk->folder, sizeof disk->folder, "%s/stepdisk-%ld", under, (long)getpid());
    if (bytes <= 0 || bytes >= STEPDISK_FOLDER_BYTES) return false;
    return posix_fs_open(&disk->files, &disk->calls, disk, (posix_fs_dir_t){disk->folder, STEPDISK_FOLDER_MODE}) == PORTS_KFS_OK;
}

ports_kfs_t stepdisk_port(stepdisk *disk) {
    return posix_fs_port(&disk->files);
}

static bool drop_first_file(ports_kfs_t port, bool *more) {
    ports_kfs_dirent_t entry;
    uint32_t count = 0;
    bool others = false;
    *more = false;
    if (port.ops->list(port.ctx, core_str_from_cstr(""), (ports_kfs_page_t){&entry, 1, &count, &others}) != PORTS_KFS_OK) return false;
    if (count == 0) return true;
    *more = true;
    return port.ops->remove(port.ctx, (core_str_t){entry.name, entry.name_len}) == PORTS_KFS_OK;
}

bool stepdisk_close(stepdisk *disk) {
    ports_kfs_t port = stepdisk_port(disk);
    bool more = true;
    uint32_t file;
    disk->step.left = 0;
    disk->sync.left = 0;
    for (file = 0; more && file <= STEPDISK_FILES; file++) {
        if (!drop_first_file(port, &more)) return false;
    }
    posix_fs_close(&disk->files);
    return !more && rmdir(disk->folder) == 0;
}

void stepdisk_at_step(stepdisk *disk, uint32_t number, const stepdisk_ops *ops) {
    disk->step = (stepdisk_plan){number, ops};
}

bool stepdisk_waits(const stepdisk *disk) {
    return disk->step.left != 0;
}

void stepdisk_fail_sync(stepdisk *disk, uint32_t number, const stepdisk_ops *ops) {
    disk->sync = (stepdisk_plan){number, ops};
}

void stepdisk_say_longer(stepdisk *disk, uint32_t bytes) {
    disk->longer = bytes;
}
