#ifndef LIB_DRV_TREEPUT_TESTS_TREEPUT_CALLS_H
#define LIB_DRV_TREEPUT_TESTS_TREEPUT_CALLS_H

#include <dirent.h>
#include <fcntl.h>
#include <stdint.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

enum {
    CALL_OPEN_FOLDER = O_RDONLY | __O_DIRECTORY | __O_NOFOLLOW | __O_CLOEXEC,
    CALL_OPEN_FILE = O_RDONLY | __O_NOFOLLOW | __O_CLOEXEC,
    CALL_OPEN_WRITE = O_WRONLY | O_CREAT | O_TRUNC | __O_NOFOLLOW | __O_CLOEXEC,
    CALL_HERE = -100,
    CALL_THE_LINK_ITSELF = 0x100,
    CALL_REMOVE_FOLDER = 0x200
};

extern int32_t openat(int32_t above, const char *path, int32_t flags, ...);
extern int32_t mkdirat(int32_t above, const char *path, mode_t mode);
extern int32_t symlinkat(const char *target, int32_t above, const char *path);
extern int32_t renameat(int32_t from, const char *old, int32_t above, const char *path);
extern int32_t unlinkat(int32_t above, const char *path, int32_t flags);
extern int32_t fchmod(int32_t file, mode_t mode);
extern int32_t fchmodat(int32_t above, const char *path, mode_t mode, int32_t flags);
extern int32_t fstatat(int32_t above, const char *restrict path, struct stat *restrict facts, int32_t flags);
extern int32_t utimensat(int32_t above, const char *path, const struct timespec times[2], int32_t flags);
extern ssize_t readlinkat(int32_t above, const char *restrict path, char *restrict bytes, size_t capacity);
extern DIR *fdopendir(int32_t folder);

#endif
