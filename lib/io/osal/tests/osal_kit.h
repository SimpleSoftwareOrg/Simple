#ifndef LIB_IO_OSAL_TESTS_OSAL_KIT_H
#define LIB_IO_OSAL_TESTS_OSAL_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/ports/ports.h"
#include "lib/io/osal/osal.h"

enum {
    OP_ATTR_INIT, OP_ATTR_DESTROY, OP_ATTR_SETSTACK, OP_THREAD_CREATE, OP_THREAD_JOIN,
    OP_MATTR_INIT, OP_MATTR_DESTROY, OP_MATTR_PI, OP_MUTEX_INIT, OP_MUTEX_LOCK, OP_MUTEX_UNLOCK, OP_MUTEX_DESTROY,
    OP_CATTR_INIT, OP_CATTR_DESTROY, OP_CATTR_CLOCK, OP_COND_INIT, OP_COND_WAIT, OP_COND_TIMEDWAIT, OP_COND_SIGNAL,
    OP_COND_BROADCAST, OP_COND_DESTROY, OP_RT_GET, OP_RT_SET, OP_NICE_GET, OP_NICE_SET, OP_MLOCKALL, OP_PREFAULT,
    OP_COUNT
};

typedef struct call_t {
    int32_t op;
    uintptr_t p0, p1;
    int64_t a, b;
} call_t;

typedef struct fake_t {
    call_t log[16];
    size_t n;
    int err[OP_COUNT];
    int run_entry;
    void *(*entry)(void *);
    void *entry_arg;
    void *entry_ret;
    unsigned char join_seen[OSAL_TID_SIZE];
    uint64_t next_tid;
    int rt_cur, nice_cur;
    int rt_set, nice_set;
    int mlock_flags;
    size_t prefault_bytes;
} fake_t;

typedef struct emap_t {
    int e;
    ports_os_err_t r;
} emap_t;

extern fake_t osal_fake;
extern osal_t osal_obj;
extern ports_osal_t osal_port_test;
extern const osal_sys_t osal_fake_sys;
extern const emap_t osal_map_g[11];

#define OSAL_ARR_LEN(a) (sizeof(a) / sizeof((a)[0]))
#define OSAL_CALL(fn, ...) osal_port_test.ops->fn(osal_port_test.ctx, __VA_ARGS__)
#define OSAL_SEQ(t, ...)                                                                                           \
    do {                                                                                                           \
        const int e_[] = {__VA_ARGS__};                                                                            \
        CHECK_EQ_U64(t, osal_fake.n, OSAL_ARR_LEN(e_));                                                            \
        CHECK(t, osal_seq_is(e_, OSAL_ARR_LEN(e_)));                                                               \
    } while (0)

void osal_setup(ctest_t *t);
void osal_clear_log(void);
__attribute__((warn_unused_result)) bool osal_seq_is(const int *ops, size_t n);
__attribute__((warn_unused_result)) bool osal_bytes_are(const void *p, size_t n, unsigned char v);

#endif
