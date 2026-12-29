#ifndef POSIX_FLOCK_POSIX_FLOCK_H
#define POSIX_FLOCK_POSIX_FLOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"

enum { PFLOCK_PATH_BYTES = 1024, PFLOCK_STEP_MS = 10 };

typedef struct pflock_sys {
    int64_t (*open)(void *context, const char *path);
    int64_t (*lock)(void *context, int32_t descriptor);
    void (*close)(void *context, int32_t descriptor);
    uint64_t (*now_ms)(void *context);
    void (*pause)(void *context, uint64_t milliseconds);
} pflock_sys;

extern const pflock_sys pflock_sys_libc;

typedef struct pflock {
    const pflock_sys *sys;
    void *context;
    int32_t descriptor;
    char path[PFLOCK_PATH_BYTES];
} pflock;

__attribute__((warn_unused_result)) bool pflock_init(pflock *lock, const pflock_sys *sys, void *context);
__attribute__((warn_unused_result)) bool pflock_init_real(pflock *lock);
__attribute__((warn_unused_result)) ports_lock_t pflock_port(pflock *lock);

#endif
