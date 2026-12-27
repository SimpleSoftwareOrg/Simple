#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>

#include "apps/factory/keyfiles/factory_model.h"
#include "lib/io/posix_fs/posix_fs.h"

static int64_t libc_open_read(void *ctx, const char *path) {
    int64_t descriptor = posix_fs_open_file(path);
    (void)ctx;
    return descriptor < 0 ? -1 : descriptor;
}

static int64_t libc_mode_of(void *ctx, int64_t descriptor) {
    struct stat facts;
    (void)ctx;
    if (descriptor < 0 || descriptor > INT_MAX || fstat(descriptor & INT_MAX, &facts) != 0) return -1;
    if (!S_ISREG(facts.st_mode)) return -1;
    return (int64_t)(facts.st_mode & FACTORY_MODEL_MODE_BITS);
}

static int64_t libc_read(void *ctx, int64_t descriptor, void *bytes, size_t len) {
    (void)ctx;
    if (descriptor < 0 || descriptor > INT_MAX) return -1;
    return read(descriptor & INT_MAX, bytes, len);
}

static void libc_close(void *ctx, int64_t descriptor) {
    (void)ctx;
    if (descriptor >= 0 && descriptor <= INT_MAX) (void)close(descriptor & INT_MAX);
}

const factory_model_sys factory_model_sys_libc = {
    .open_read = libc_open_read, .mode_of = libc_mode_of, .read = libc_read, .close = libc_close};
