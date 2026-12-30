#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "lib/base/core/units.h"
#include "lib/io/posix_flock/posix_flock.h"

static int64_t sys_open(void *context, const char *path) {
    (void)context;
    int descriptor = open(path, O_RDONLY | O_CREAT | O_NONBLOCK | O_CLOEXEC, S_IRUSR | S_IWUSR);
    return descriptor < 0 ? -(int64_t)errno : (int64_t)descriptor;
}

static int64_t sys_lock(void *context, int32_t descriptor) {
    (void)context;
    return flock(descriptor, LOCK_EX | LOCK_NB) == 0 ? 0 : -(int64_t)errno;
}

static void sys_close(void *context, int32_t descriptor) {
    (void)context;
    (void)flock(descriptor, LOCK_UN);
    (void)close(descriptor);
}

static uint64_t sys_now(void *context) {
    struct timespec now;
    (void)context;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return UINT64_MAX;
    }
    return (uint64_t)now.tv_sec * CORE_MILLIS_PER_SECOND + (uint64_t)now.tv_nsec / CORE_NANOS_PER_MILLI;
}

static void sys_pause(void *context, uint64_t milliseconds) {
    struct timespec span = {.tv_sec = (time_t)(milliseconds / CORE_MILLIS_PER_SECOND),
                            .tv_nsec = (long)(milliseconds % CORE_MILLIS_PER_SECOND) * CORE_NANOS_PER_MILLI};
    (void)context;
    (void)nanosleep(&span, NULL);
}

const pflock_sys pflock_sys_libc = {
    .open = sys_open, .lock = sys_lock, .close = sys_close, .now_ms = sys_now, .pause = sys_pause};
