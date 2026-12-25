#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "lib/drv/figurefile/figurefile.h"

extern int64_t syscall(int64_t number, ...);

enum {
    FIGUREFILE_AT_FDCWD = -100,
    FIGUREFILE_AT_SYMLINK_NOFOLLOW = 0x100,
    FIGUREFILE_AT_EMPTY_PATH = 0x1000,
    FIGUREFILE_STATX_BASIC = 0x07ff,
    FIGUREFILE_STATX_SIZE = 256
};

typedef struct figurefile_statx_time {
    int64_t seconds;
    uint32_t nanos;
    int32_t reserved;
} figurefile_statx_time;

typedef struct figurefile_statx {
    uint32_t mask;
    uint32_t block_size;
    uint64_t attributes;
    uint32_t links;
    uint32_t owner;
    uint32_t group;
    uint16_t mode;
    uint16_t spare_mode;
    uint64_t number;
    uint64_t size;
    uint64_t blocks;
    uint64_t attributes_mask;
    figurefile_statx_time accessed;
    figurefile_statx_time born;
    figurefile_statx_time status_changed;
    figurefile_statx_time modified;
    uint32_t device_major;
    uint32_t device_minor;
    uint32_t host_major;
    uint32_t host_minor;
    uint64_t mount_id;
    uint32_t memory_align;
    uint32_t offset_align;
    uint64_t reserved[12];
} figurefile_statx;

_Static_assert(sizeof(figurefile_statx) == FIGUREFILE_STATX_SIZE, "statx size mismatch");

static figurefile_mark figurefile_mark_from(const figurefile_statx *status) {
    return (figurefile_mark){.size = status->size,
                             .number = status->number,
                             .changed_s = status->modified.seconds,
                             .changed_ns = (int64_t)status->modified.nanos,
                             .plain = S_ISREG(status->mode)};
}

static int64_t figurefile_sys_see(void *context, const char *address, figurefile_mark *mark) {
    figurefile_statx status = {0};
    (void)context;
    if (syscall(SYS_statx, FIGUREFILE_AT_FDCWD, address, FIGUREFILE_AT_SYMLINK_NOFOLLOW, FIGUREFILE_STATX_BASIC, &status) != 0)
        return -(int64_t)errno;
    *mark = figurefile_mark_from(&status);
    return 0;
}

static int64_t figurefile_read_all(int file, figurefile_reading *reading) {
    figurefile_statx status = {0};
    ssize_t got;
    reading->length = 0;
    do {
        got = read(file, reading->bytes + reading->length, reading->capacity - reading->length);
        reading->length += got > 0 ? (size_t)got : 0u;
    } while (got > 0 || (got < 0 && errno == EINTR));
    if (got < 0 || syscall(SYS_statx, file, "", FIGUREFILE_AT_EMPTY_PATH, FIGUREFILE_STATX_BASIC, &status) != 0)
        return -(int64_t)errno;
    reading->mark = figurefile_mark_from(&status);
    return 0;
}

static int64_t figurefile_sys_read(void *context, const char *address, figurefile_reading *reading) {
    int file = open(address, O_RDONLY | __O_NOFOLLOW | O_NONBLOCK | O_NOCTTY | __O_CLOEXEC);
    int64_t result;
    (void)context;
    if (file < 0) return -(int64_t)errno;
    result = figurefile_read_all(file, reading);
    (void)close(file);
    return result;
}

const figurefile_sys figurefile_sys_libc = {.see = figurefile_sys_see, .read = figurefile_sys_read};
