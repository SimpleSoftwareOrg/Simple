#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <time.h>

#include "lib/io/osal/osal.h"

_Static_assert(sizeof(pthread_t) <= OSAL_TID_SIZE, "pthread_t fits the thread id slot");
_Static_assert(sizeof(pthread_attr_t) <= OSAL_ATTR_SIZE, "pthread_attr_t fits osal_attr_t");
_Static_assert(sizeof(pthread_mutexattr_t) <= OSAL_ATTR_SIZE, "pthread_mutexattr_t fits osal_attr_t");
_Static_assert(sizeof(pthread_condattr_t) <= OSAL_ATTR_SIZE, "pthread_condattr_t fits osal_attr_t");
_Static_assert(sizeof(pthread_mutex_t) <= PORTS_MUTEX_SIZE, "pthread_mutex_t fits ports_mutex_t");
_Static_assert(sizeof(pthread_cond_t) <= PORTS_COND_SIZE, "pthread_cond_t fits ports_cond_t");
_Static_assert(_Alignof(pthread_t) <= 16 && _Alignof(pthread_mutex_t) <= 16 && _Alignof(pthread_cond_t) <= 16 &&
                   _Alignof(pthread_attr_t) <= 16,
               "native types need no more than 16-byte alignment");

enum { PAGE_BYTES = 4096, OWN_FRAMES_BYTES = 1024 };

static int s_attr_init(void *ctx, void *attr) { (void)ctx; return pthread_attr_init(attr); }
static int s_attr_destroy(void *ctx, void *attr) { (void)ctx; return pthread_attr_destroy(attr); }
static int s_attr_setstack(void *ctx, void *attr, void *addr, size_t size) {
    (void)ctx;
    return pthread_attr_setstack(attr, addr, size);
}
static int s_thread_create(void *ctx, void *slot, const void *attr, osal_entry_t entry) {
    pthread_t tid;
    int rc;
    (void)ctx;
    rc = pthread_create(&tid, attr, entry.fn, entry.arg);
    if (rc == 0) {
        memcpy(slot, &tid, sizeof tid);
    }
    return rc;
}
static int s_thread_join(void *ctx, void *slot) {
    pthread_t tid;
    (void)ctx;
    memcpy(&tid, slot, sizeof tid);
    return pthread_join(tid, NULL);
}
static int s_mattr_init(void *ctx, void *attr) { (void)ctx; return pthread_mutexattr_init(attr); }
static int s_mattr_destroy(void *ctx, void *attr) { (void)ctx; return pthread_mutexattr_destroy(attr); }
static int s_mattr_inherit(void *ctx, void *attr) {
    (void)ctx;
    return pthread_mutexattr_setprotocol(attr, PTHREAD_PRIO_INHERIT);
}
static int s_mutex_init(void *ctx, void *m, const void *attr) { (void)ctx; return pthread_mutex_init(m, attr); }
static int s_mutex_lock(void *ctx, void *m) { (void)ctx; return pthread_mutex_lock(m); }
static int s_mutex_unlock(void *ctx, void *m) { (void)ctx; return pthread_mutex_unlock(m); }
static int s_mutex_destroy(void *ctx, void *m) { (void)ctx; return pthread_mutex_destroy(m); }
static int s_cattr_init(void *ctx, void *attr) { (void)ctx; return pthread_condattr_init(attr); }
static int s_cattr_destroy(void *ctx, void *attr) { (void)ctx; return pthread_condattr_destroy(attr); }
static int s_cattr_clock(void *ctx, void *attr) {
    (void)ctx;
    return pthread_condattr_setclock(attr, CLOCK_MONOTONIC);
}
static int s_cond_init(void *ctx, void *c, const void *attr) { (void)ctx; return pthread_cond_init(c, attr); }
static int s_cond_wait(void *ctx, void *c, void *m) { (void)ctx; return pthread_cond_wait(c, m); }
static int s_cond_timedwait(void *ctx, void *c, void *m, osal_deadline_t deadline) {
    (void)ctx;
    struct timespec ts;
    ts.tv_sec = (time_t)deadline.sec;
    ts.tv_nsec = (long)deadline.nsec;
    return pthread_cond_timedwait(c, m, &ts);
}
static int s_cond_signal(void *ctx, void *c) { (void)ctx; return pthread_cond_signal(c); }
static int s_cond_broadcast(void *ctx, void *c) { (void)ctx; return pthread_cond_broadcast(c); }
static int s_cond_destroy(void *ctx, void *c) { (void)ctx; return pthread_cond_destroy(c); }

static int s_rt_prio_get(void *ctx, int *prio) {
    (void)ctx;
    int policy;
    struct sched_param sp;
    int rc = pthread_getschedparam(pthread_self(), &policy, &sp);
    if (rc != 0) {
        return rc;
    }
    *prio = (policy == SCHED_FIFO || policy == SCHED_RR) ? sp.sched_priority : 0;
    return 0;
}

static int s_rt_prio_set_fifo(void *ctx, int prio) {
    (void)ctx;
    struct sched_param sp;
    sp.sched_priority = prio;
    return pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);
}

static int s_nice_get(void *ctx, osal_nice *nice) {
    (void)ctx;
    errno = 0;
    int v = getpriority(PRIO_PROCESS, 0);
    if (v == -1 && errno != 0) {
        return errno;
    }
    nice->value = v;
    return 0;
}

static int s_nice_set(void *ctx, int nice) {
    (void)ctx;
    return setpriority(PRIO_PROCESS, 0, nice) == 0 ? 0 : errno;
}

static int s_mlockall(void *ctx, int flags) {
    (void)ctx;
    return mlockall(flags) == 0 ? 0 : errno;
}

static uintptr_t addr_of(const volatile void *ptr) {
    uintptr_t addr = 0;
    memcpy(&addr, &ptr, sizeof addr);
    return addr;
}

static void prefault_pages(volatile unsigned char *top, size_t n) {
    for (size_t off = 0; off < n; off += PAGE_BYTES) {
        *(top - off) = 0;
    }
}

static void s_stack_prefault(void *ctx, size_t bytes) {
    (void)ctx;
    pthread_attr_t attr;
    void *bottom = NULL;
    size_t size = 0;
    volatile unsigned char here = 0;
    if (pthread_getattr_np(pthread_self(), &attr) != 0) {
        return;
    }
    (void)pthread_attr_getstack(&attr, &bottom, &size);
    (void)pthread_attr_destroy(&attr);
    uintptr_t here_addr = addr_of(&here);
    uintptr_t base_addr = addr_of(bottom);
    size_t min_gap = (size_t)OWN_FRAMES_BYTES + (size_t)PAGE_BYTES;
    if (here_addr <= base_addr || here_addr - base_addr <= min_gap) {
        return;
    }
    size_t room = (size_t)(here_addr - base_addr - min_gap);
    prefault_pages(&here - OWN_FRAMES_BYTES, bytes < room ? bytes : room);
}

const osal_sys_t osal_sys_libc = {
    s_attr_init, s_attr_destroy, s_attr_setstack, s_thread_create, s_thread_join,
    s_mattr_init, s_mattr_destroy, s_mattr_inherit, s_mutex_init, s_mutex_lock, s_mutex_unlock, s_mutex_destroy,
    s_cattr_init, s_cattr_destroy, s_cattr_clock, s_cond_init, s_cond_wait, s_cond_timedwait, s_cond_signal,
    s_cond_broadcast, s_cond_destroy, s_rt_prio_get, s_rt_prio_set_fifo, s_nice_get, s_nice_set, s_mlockall,
    s_stack_prefault,
};
