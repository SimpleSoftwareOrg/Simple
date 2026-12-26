#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

#include "lib/drv/boxuse/boxuse.h"

static int64_t boxuse_read_all(int file, char *bytes, size_t capacity) {
    size_t used = 0;
    ssize_t got;
    do {
        got = read(file, bytes + used, capacity - used);
        used += got > 0 ? (size_t)got : 0u;
    } while (got > 0 || (got < 0 && errno == EINTR));
    return got < 0 ? -(int64_t)errno : (int64_t)used;
}

static int64_t boxuse_sys_read(void *ctx, const char *path, char *bytes, size_t capacity) {
    int file = open(path, O_RDONLY);
    int64_t got;
    (void)ctx;
    if (file < 0) {
        return -(int64_t)errno;
    }
    got = boxuse_read_all(file, bytes, capacity);
    (void)close(file);
    return got;
}

const boxuse_sys boxuse_sys_libc = {boxuse_sys_read};
