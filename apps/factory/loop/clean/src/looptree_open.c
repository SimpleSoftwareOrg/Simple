#include "apps/factory/loop/clean/src/looptree_open.h"

#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

extern int64_t syscall(int64_t number, ...);

enum {
    LOOPTREE_OPENAT2 = 437,
    LOOPTREE_NO_OTHER_MOUNT = 0x01,
    LOOPTREE_NO_PROC_LINKS = 0x02,
    LOOPTREE_NO_LINKS = 0x04,
    LOOPTREE_ONLY_BELOW = 0x08,
    LOOPTREE_NAME_ONLY = __O_PATH | __O_DIRECTORY | __O_CLOEXEC,
    LOOPTREE_OWN_MODE = 0700,
    LOOPTREE_PROC_BYTES = 64
};

typedef struct looptree_how {
    uint64_t flags;
    uint64_t mode;
    uint64_t resolve;
} looptree_how;

static int32_t looptree_file(int64_t answer) {
    return answer < 0 || answer > INT32_MAX ? -1 : answer & INT32_MAX;
}

int32_t looptree_open_top(const char *path) {
    return open(path, LOOPTREE_NAME_ONLY);
}

static int32_t looptree_open_as(int32_t above, const char *name, uint64_t flags) {
    const looptree_how how = {
        .flags = flags | __O_NOFOLLOW,
        .resolve = LOOPTREE_NO_OTHER_MOUNT | LOOPTREE_NO_PROC_LINKS | LOOPTREE_NO_LINKS | LOOPTREE_ONLY_BELOW,
    };
    return looptree_file(syscall(LOOPTREE_OPENAT2, above, name, &how, sizeof how));
}

int32_t looptree_open_below(int32_t above, const char *name) {
    return looptree_open_as(above, name, LOOPTREE_NAME_ONLY);
}

static bool looptree_own(int32_t folder) {
    char path[LOOPTREE_PROC_BYTES];
    struct stat facts;
    if (fstat(folder, &facts) != 0) return false;
    if ((facts.st_mode & LOOPTREE_OWN_MODE) == LOOPTREE_OWN_MODE) return true;
    (void)snprintf(path, sizeof path, "/proc/self/fd/%d", folder);
    return chmod(path, LOOPTREE_OWN_MODE) == 0;
}

int32_t looptree_open_whole(int32_t above, const char *name) {
    const int32_t folder = looptree_open_below(above, name);
    int32_t whole = -1;
    int32_t error;
    if (folder < 0) return -1;
    if (looptree_own(folder)) whole = looptree_open_as(folder, ".", O_RDONLY | __O_DIRECTORY | __O_CLOEXEC);
    error = errno;
    (void)close(folder);
    errno = error;
    return whole;
}
