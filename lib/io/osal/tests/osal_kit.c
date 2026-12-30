#include <errno.h>
#include <string.h>

#include "lib/io/osal/tests/osal_kit.h"

fake_t osal_fake;
osal_t osal_obj;
ports_osal_t osal_port_test;

const emap_t osal_map_g[11] = {
    {EAGAIN, PORTS_OS_E_RESOURCE}, {ENOMEM, PORTS_OS_E_RESOURCE}, {EPERM, PORTS_OS_E_PERM},
    {EACCES, PORTS_OS_E_PERM},     {ENOSYS, PORTS_OS_E_UNSUPPORTED}, {ENOTSUP, PORTS_OS_E_UNSUPPORTED},
    {EINVAL, PORTS_OS_E_ARG},      {EBUSY, PORTS_OS_E_ARG},       {EIO, PORTS_OS_E_FAIL},
    {EINTR, PORTS_OS_E_FAIL},      {EDEADLK, PORTS_OS_E_FAIL},
};

static int rec_call(call_t call) {
    if (osal_fake.n < sizeof osal_fake.log / sizeof osal_fake.log[0]) {
        osal_fake.log[osal_fake.n] = call;
    }
    osal_fake.n++;
    return osal_fake.err[call.op];
}

static uintptr_t ptr_word(const void *ptr) {
    uintptr_t addr = 0;
    memcpy(&addr, &ptr, sizeof addr);
    return addr;
}

static int f_attr_init(void *x, void *at) { (void)x; return rec_call((call_t){OP_ATTR_INIT, ptr_word(at), 0, 0, 0}); }
static int f_attr_destroy(void *x, void *at) { (void)x; return rec_call((call_t){OP_ATTR_DESTROY, ptr_word(at), 0, 0, 0}); }
static int f_setstack(void *x, void *at, void *addr, size_t sz) {
    (void)x;
    return rec_call((call_t){OP_ATTR_SETSTACK, ptr_word(at), ptr_word(addr), (int64_t)sz, 0});
}

static void fill_fake_tid(unsigned char *slot) {
    osal_fake.next_tid++;
    memset(slot, 0, OSAL_TID_SIZE);
    for (unsigned i = 0; i < 8; i++) {
        slot[i] = (unsigned char)(osal_fake.next_tid >> (8u * i));
        slot[8 + i] = (unsigned char)(0xA0u + osal_fake.next_tid + i);
    }
}

static int f_create(void *x, void *slot, const void *at, osal_entry_t entry) {
    (void)x;
    int rc = rec_call((call_t){OP_THREAD_CREATE, ptr_word(slot), ptr_word(at), (int64_t)ptr_word(entry.arg), 0});
    osal_fake.entry = entry.fn;
    osal_fake.entry_arg = entry.arg;
    if (rc != 0) {
        memset(slot, 0xEE, OSAL_TID_SIZE);
        return rc;
    }
    fill_fake_tid(slot);
    if (osal_fake.run_entry) {
        osal_fake.entry_ret = entry.fn(entry.arg);
    }
    return 0;
}

static int f_join(void *x, void *slot) {
    (void)x;
    memcpy(osal_fake.join_seen, slot, OSAL_TID_SIZE);
    return rec_call((call_t){OP_THREAD_JOIN, ptr_word(slot), 0, 0, 0});
}
static int f_mattr_init(void *x, void *at) { (void)x; return rec_call((call_t){OP_MATTR_INIT, ptr_word(at), 0, 0, 0}); }
static int f_mattr_destroy(void *x, void *at) { (void)x; return rec_call((call_t){OP_MATTR_DESTROY, ptr_word(at), 0, 0, 0}); }
static int f_mattr_pi(void *x, void *at) { (void)x; return rec_call((call_t){OP_MATTR_PI, ptr_word(at), 0, 0, 0}); }
static int f_mutex_init(void *x, void *m, const void *at) {
    (void)x;
    memset(m, 0xEE, PORTS_MUTEX_SIZE);
    return rec_call((call_t){OP_MUTEX_INIT, ptr_word(m), ptr_word(at), 0, 0});
}
static int f_mutex_lock(void *x, void *m) { (void)x; return rec_call((call_t){OP_MUTEX_LOCK, ptr_word(m), 0, 0, 0}); }
static int f_mutex_unlock(void *x, void *m) { (void)x; return rec_call((call_t){OP_MUTEX_UNLOCK, ptr_word(m), 0, 0, 0}); }
static int f_mutex_destroy(void *x, void *m) { (void)x; return rec_call((call_t){OP_MUTEX_DESTROY, ptr_word(m), 0, 0, 0}); }
static int f_cattr_init(void *x, void *at) { (void)x; return rec_call((call_t){OP_CATTR_INIT, ptr_word(at), 0, 0, 0}); }
static int f_cattr_destroy(void *x, void *at) { (void)x; return rec_call((call_t){OP_CATTR_DESTROY, ptr_word(at), 0, 0, 0}); }
static int f_cattr_clock(void *x, void *at) { (void)x; return rec_call((call_t){OP_CATTR_CLOCK, ptr_word(at), 0, 0, 0}); }
static int f_cond_init(void *x, void *c, const void *at) {
    (void)x;
    memset(c, 0xEE, PORTS_COND_SIZE);
    return rec_call((call_t){OP_COND_INIT, ptr_word(c), ptr_word(at), 0, 0});
}
static int f_cond_wait(void *x, void *c, void *m) {
    (void)x;
    return rec_call((call_t){OP_COND_WAIT, ptr_word(c), ptr_word(m), 0, 0});
}
static int f_cond_timed(void *x, void *c, void *m, osal_deadline_t dl) {
    (void)x;
    return rec_call((call_t){OP_COND_TIMEDWAIT, ptr_word(c), ptr_word(m), dl.sec, dl.nsec});
}
static int f_cond_signal(void *x, void *c) { (void)x; return rec_call((call_t){OP_COND_SIGNAL, ptr_word(c), 0, 0, 0}); }
static int f_cond_bcast(void *x, void *c) { (void)x; return rec_call((call_t){OP_COND_BROADCAST, ptr_word(c), 0, 0, 0}); }
static int f_cond_destroy(void *x, void *c) { (void)x; return rec_call((call_t){OP_COND_DESTROY, ptr_word(c), 0, 0, 0}); }
static int f_rt_get(void *x, int *p) {
    (void)x;
    int rc = rec_call((call_t){OP_RT_GET, 0, 0, 0, 0});
    *p = rc != 0 ? 0x7f : osal_fake.rt_cur;
    return rc;
}
static int f_rt_set(void *x, int p) {
    (void)x;
    osal_fake.rt_set = p;
    return rec_call((call_t){OP_RT_SET, 0, 0, p, 0});
}
static int f_nice_get(void *x, osal_nice *p) {
    (void)x;
    int rc = rec_call((call_t){OP_NICE_GET, 0, 0, 0, 0});
    p->value = rc != 0 ? 0x7f : osal_fake.nice_cur;
    return rc;
}
static int f_nice_set(void *x, int p) {
    (void)x;
    osal_fake.nice_set = p;
    return rec_call((call_t){OP_NICE_SET, 0, 0, p, 0});
}
static int f_mlockall(void *x, int flags) {
    (void)x;
    osal_fake.mlock_flags = flags;
    return rec_call((call_t){OP_MLOCKALL, 0, 0, flags, 0});
}
static void f_prefault(void *x, size_t bytes) {
    (void)x;
    osal_fake.prefault_bytes = bytes;
    (void)rec_call((call_t){OP_PREFAULT, 0, 0, (int64_t)bytes, 0});
}

const osal_sys_t osal_fake_sys = {
    f_attr_init, f_attr_destroy, f_setstack, f_create, f_join,
    f_mattr_init, f_mattr_destroy, f_mattr_pi, f_mutex_init, f_mutex_lock, f_mutex_unlock, f_mutex_destroy,
    f_cattr_init, f_cattr_destroy, f_cattr_clock, f_cond_init, f_cond_wait, f_cond_timed, f_cond_signal,
    f_cond_bcast, f_cond_destroy, f_rt_get, f_rt_set, f_nice_get, f_nice_set, f_mlockall, f_prefault,
};

void osal_setup(ctest_t *t) {
    memset(&osal_fake, 0, sizeof osal_fake);
    memset(&osal_obj, 0, sizeof osal_obj);
    osal_port_test = osal_port_over(&osal_obj, &osal_fake_sys, &osal_fake);
    CHECK(t, osal_port_test.ops != NULL);
}

void osal_clear_log(void) { osal_fake.n = 0; }

bool osal_seq_is(const int *ops, size_t n) {
    if (osal_fake.n != n || n > sizeof osal_fake.log / sizeof osal_fake.log[0]) {
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        if (osal_fake.log[i].op != ops[i]) {
            return false;
        }
    }
    return true;
}

bool osal_bytes_are(const void *p, size_t n, unsigned char v) {
    const unsigned char *b = p;
    for (size_t i = 0; i < n; i++) {
        if (b[i] != v) {
            return false;
        }
    }
    return true;
}
