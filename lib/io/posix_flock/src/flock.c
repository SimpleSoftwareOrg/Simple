#include <errno.h>
#include <stddef.h>
#include <string.h>

#include "lib/io/posix_flock/posix_flock.h"

enum { PFLOCK_FREE = -1 };

static bool take_path(pflock *lock, core_str_t key) {
    if (key.ptr == NULL || key.len == 0 || key.len >= sizeof lock->path || memchr(key.ptr, '\0', key.len) != NULL) {
        return false;
    }
    memcpy(lock->path, key.ptr, key.len);
    lock->path[key.len] = '\0';
    return true;
}

static bool wait_step(const pflock *lock, uint64_t deadline_ms) {
    uint64_t left = PFLOCK_STEP_MS;
    if (deadline_ms != PORTS_NO_DEADLINE) {
        uint64_t now = lock->sys->now_ms(lock->context);
        left = now < deadline_ms ? deadline_ms - now : 0;
    }
    if (left == 0) {
        return false;
    }
    lock->sys->pause(lock->context, left < PFLOCK_STEP_MS ? left : PFLOCK_STEP_MS);
    return true;
}

static ports_lock_err_t lock_opened(pflock *lock, int32_t descriptor, uint64_t deadline_ms) {
    int64_t result = lock->sys->lock(lock->context, descriptor);
    while (result == -EWOULDBLOCK && wait_step(lock, deadline_ms)) {
        result = lock->sys->lock(lock->context, descriptor);
    }
    if (result == 0) {
        lock->descriptor = descriptor;
        return PORTS_LOCK_OK;
    }
    lock->sys->close(lock->context, descriptor);
    return result == -EWOULDBLOCK ? PORTS_LOCK_E_BUSY : PORTS_LOCK_E_ERROR;
}

static ports_lock_err_t flock_acquire(void *context, core_str_t key, uint64_t deadline_ms) {
    pflock *lock = context;
    int64_t descriptor;
    if (lock->descriptor != PFLOCK_FREE) {
        return PORTS_LOCK_E_HELD;
    }
    if (!take_path(lock, key)) {
        return PORTS_LOCK_E_ARG;
    }
    descriptor = lock->sys->open(lock->context, lock->path);
    if (descriptor < 0 || descriptor > INT32_MAX) {
        return PORTS_LOCK_E_ERROR;
    }
    return lock_opened(lock, descriptor & INT32_MAX, deadline_ms);
}

static ports_lock_err_t flock_release(void *context) {
    pflock *lock = context;
    if (lock->descriptor == PFLOCK_FREE) {
        return PORTS_LOCK_E_NOT_HELD;
    }
    lock->sys->close(lock->context, lock->descriptor);
    lock->descriptor = PFLOCK_FREE;
    return PORTS_LOCK_OK;
}

static bool flock_held(void *context) {
    const pflock *lock = context;
    return lock->descriptor != PFLOCK_FREE;
}

static const ports_lock_ops_t flock_ops = {.acquire = flock_acquire, .release = flock_release, .held = flock_held};

bool pflock_init(pflock *lock, const pflock_sys *sys, void *context) {
    if (lock == NULL || sys == NULL) {
        return false;
    }
    if (sys->open == NULL || sys->lock == NULL || sys->close == NULL || sys->now_ms == NULL || sys->pause == NULL) {
        return false;
    }
    *lock = (pflock){.sys = sys, .context = context, .descriptor = PFLOCK_FREE};
    return true;
}

bool pflock_init_real(pflock *lock) {
    return pflock_init(lock, &pflock_sys_libc, NULL);
}

ports_lock_t pflock_port(pflock *lock) {
    return (ports_lock_t){.ops = &flock_ops, .ctx = lock};
}
