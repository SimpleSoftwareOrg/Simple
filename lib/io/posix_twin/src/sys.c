#define _GNU_SOURCE
#include <errno.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <unistd.h>

#include "lib/io/posix_twin/posix_twin.h"

static int64_t sys_page_bytes(void *context) {
    (void)context;
    return sysconf(_SC_PAGESIZE);
}

static int64_t sys_create(void *context) {
    (void)context;
    const int file = memfd_create("posix_twin", MFD_CLOEXEC);
    return file < 0 ? -(int64_t)errno : (int64_t)file;
}

static int64_t sys_resize(void *context, int32_t file, size_t bytes) {
    (void)context;
    return ftruncate(file, (off_t)bytes) == 0 ? 0 : -(int64_t)errno;
}

static int64_t sys_map(void *context, ptwin_area place, int32_t file, ptwin_kind kind) {
    static const int flags[] = {
        [PTWIN_KIND_TRUE] = MAP_SHARED, [PTWIN_KIND_TRIAL] = MAP_PRIVATE, [PTWIN_KIND_PLAIN] = MAP_PRIVATE | MAP_ANONYMOUS};
    (void)context;
    const void *got = mmap(place.pages, place.count * sizeof *place.pages, PROT_READ | PROT_WRITE, MAP_FIXED | flags[kind], file, 0);
    return got == place.pages ? 0 : -(int64_t)errno;
}

static int64_t sys_drop(void *context, ptwin_area place) {
    (void)context;
    return madvise(place.pages, place.count * sizeof *place.pages, MADV_DONTNEED) == 0 ? 0 : -(int64_t)errno;
}

static void sys_close(void *context, int32_t file) {
    (void)context;
    (void)close(file);
}

const ptwin_sys ptwin_sys_libc = {.page_bytes = sys_page_bytes,
                                  .create = sys_create,
                                  .resize = sys_resize,
                                  .map = sys_map,
                                  .drop = sys_drop,
                                  .close = sys_close};
