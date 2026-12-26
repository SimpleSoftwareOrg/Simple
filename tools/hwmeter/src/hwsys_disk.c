#include <fcntl.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/sysmacros.h>
#include <unistd.h>

#include "tools/hwmeter/hwsys.h"

extern int64_t pwrite(int32_t file, const void *bytes, size_t count, int64_t offset);

enum { HWSYS_KIB = 1024 };

static int64_t hwsys_kib(uint64_t blocks, uint64_t size) {
    return blocks > INT64_MAX / (size + 1u) ? HWLINE_UNKNOWN : (int64_t)(blocks * size / HWSYS_KIB);
}

bool hwsys_space(void *ctx, const char *path, hwspace *space) {
    struct stat about;
    struct statvfs left;
    (void)ctx;
    if (stat(path, &about) != 0 || statvfs(path, &left) != 0) {
        return false;
    }
    space->size_kib = hwsys_kib(left.f_blocks, left.f_frsize);
    space->free_kib = hwsys_kib(left.f_bavail, left.f_frsize);
    space->device = (kerndevice){major(about.st_dev), minor(about.st_dev)};
    return true;
}

bool hwsys_open_through(const char *path, int32_t *file) {
    *file = open(path, O_WRONLY | O_CREAT | O_EXCL | __O_DIRECT, S_IRUSR | S_IWUSR);
    return *file >= 0 && unlink(path) == 0;
}

bool hwsys_write_through(void *file, const void *bytes, size_t count, uint64_t offset) {
    const int32_t *opened = file;
    return pwrite(*opened, bytes, count, (int64_t)offset) == (int64_t)count;
}
