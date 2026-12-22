#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>

#include "lib/io/posix_fs/posix_fs.h"

enum { POSIX_FS_OPEN_TRIES = 16 };

int64_t posix_fs_open_file(const char *path) {
    if (path == NULL || path[0] == '\0') return -(int64_t)EINVAL;
    for (uint32_t attempt = 0u; attempt < POSIX_FS_OPEN_TRIES; attempt++) {
        int descriptor = open(path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NOCTTY | O_NONBLOCK);
        if (descriptor >= 0) return descriptor;
        if (errno != EINTR) return -(int64_t)errno;
    }
    return -(int64_t)EINTR;
}
