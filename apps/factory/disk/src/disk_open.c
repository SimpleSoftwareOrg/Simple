#include "apps/factory/disk/disk_open.h"

#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <sys/stat.h>
#include <unistd.h>

extern int32_t openat(int32_t dir_fd, const char *path, int32_t flags, ...);

enum { DISK_OPEN_FOLDER = 00200000, DISK_OPEN_NOFOLLOW = 00400000, DISK_OPEN_CLOEXEC = 02000000 };

static disk_open_t disk_open_failure(int32_t error) {
    if (error == ENOENT) {
        return DISK_OPEN_GONE;
    }
    if (error == ELOOP || error == ENOTDIR) {
        return DISK_OPEN_REPLACED;
    }
    return DISK_OPEN_CLOSED;
}

disk_open_t disk_open_child(int32_t parent_fd, const char *name, const struct stat *seen, disk_child_t *child) {
    child->descriptor = openat(parent_fd, name, O_RDONLY | DISK_OPEN_FOLDER | DISK_OPEN_NOFOLLOW | DISK_OPEN_CLOEXEC);
    if (child->descriptor < 0) {
        return disk_open_failure(errno);
    }
    if (fstat(child->descriptor, &child->facts) != 0) {
        (void)close(child->descriptor);
        return DISK_OPEN_CLOSED;
    }
    if (child->facts.st_dev != seen->st_dev || child->facts.st_ino != seen->st_ino) {
        (void)close(child->descriptor);
        return DISK_OPEN_REPLACED;
    }
    return DISK_OPEN_DONE;
}

bool disk_open_is_gap(disk_open_t outcome) {
    return outcome == DISK_OPEN_CLOSED || outcome == DISK_OPEN_REPLACED;
}
