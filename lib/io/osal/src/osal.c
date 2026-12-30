#include <errno.h>
#include <string.h>
#include <sys/mman.h>

#include "lib/base/core/units.h"
#include "lib/io/osal/osal.h"

#define STARTED_AT OSAL_TID_SIZE
enum { OSAL_STACK_ALIGN = 16, FIFO_PRIORITY_MOST = 99, NICE_LEAST = -20, NICE_MOST = 19 };
static const size_t align_mask = OSAL_STACK_ALIGN - 1u;

_Static_assert(OSAL_TID_SIZE < PORTS_THREAD_SIZE, "thread handle holds the id and a started mark");
_Static_assert(sizeof(osal_sys_t) % sizeof(uintptr_t) == 0, "osal_sys_t is a table of pointers");
_Static_assert(sizeof(void (*)(void)) == sizeof(uintptr_t), "function pointers are address-sized");

typedef struct tid_slot_t {
    _Alignas(16) unsigned char b[OSAL_TID_SIZE];
} tid_slot_t;

typedef struct thread_rec_t {
    void (*fn)(void *);
    void *arg;
} thread_rec_t;

typedef struct stack_span_t {
    unsigned char *lo;
    unsigned char *hi;
} stack_span_t;

_Static_assert(sizeof(thread_rec_t) <= OSAL_STACK_RESERVE, "the record fits the reserved area");

static ports_os_err_t map_g_rest(int e) {
    switch (e) {
    case ENOSYS:
    case ENOTSUP:
#if EOPNOTSUPP != ENOTSUP
    case EOPNOTSUPP:
#endif
        return PORTS_OS_E_UNSUPPORTED;
    case ETIMEDOUT:
        return PORTS_OS_E_TIMEOUT;
    case EINVAL:
    case EBUSY:
        return PORTS_OS_E_ARG;
    default:
        return PORTS_OS_E_FAIL;
    }
}

static ports_os_err_t map_g(int e) {
    switch (e) {
    case EAGAIN:
    case ENOMEM:
        return PORTS_OS_E_RESOURCE;
    case EPERM:
    case EACCES:
        return PORTS_OS_E_PERM;
    default:
        return map_g_rest(e);
    }
}

static ports_os_err_t map_status(int e) { return e == 0 ? PORTS_OS_OK : map_g(e); }

static const osal_sys_t *sys_of(void *ctx, void **sys_ctx) {
    if (ctx == NULL) {
        *sys_ctx = NULL;
        return &osal_sys_libc;
    }
    const osal_t *o = ctx;
    *sys_ctx = o->sys_ctx;
    return o->sys;
}

static void *thread_entry(void *rec) {
    const thread_rec_t *r = rec;
    r->fn(r->arg);
    return NULL;
}

static size_t align_up_skip(const void *ptr) {
    uintptr_t addr = 0;
    memcpy(&addr, &ptr, sizeof addr);
    return (OSAL_STACK_ALIGN - (addr & align_mask)) & align_mask;
}

static bool stack_bounds(void *stack, size_t stack_size, stack_span_t *out) {
    size_t skip = align_up_skip(stack);
    if (stack_size <= skip) {
        return false;
    }
    size_t span = (stack_size - skip) & ~align_mask;
    if (span < OSAL_STACK_MIN + OSAL_STACK_RESERVE) {
        return false;
    }
    unsigned char *base = stack;
    out->lo = base + skip;
    out->hi = out->lo + span;
    return true;
}

static ports_os_err_t create_on(const osal_sys_t *s, void *sc, tid_slot_t *slot, stack_span_t span) {
    osal_attr_t attr;
    int rc = s->attr_init(sc, &attr);
    if (rc != 0) {
        return map_g(rc);
    }
    ports_os_err_t st = PORTS_OS_OK;
    rc = s->attr_setstack(sc, &attr, span.lo, (size_t)(span.hi - span.lo) - OSAL_STACK_RESERVE);
    if (rc != 0) {
        st = PORTS_OS_E_STACK;
    } else {
        osal_entry_t entry = {thread_entry, span.hi - OSAL_STACK_RESERVE};
        rc = s->thread_create(sc, slot, &attr, entry);
        if (rc != 0) {
            st = rc == EINVAL ? PORTS_OS_E_STACK : map_g(rc);
        }
    }
    (void)s->attr_destroy(sc, &attr);
    return st;
}

static ports_os_err_t op_thread_start(void *ctx, ports_thread_t *t, void *stack, size_t stack_size,
                                      ports_thread_fn_t fn, void *arg) {
    stack_span_t span;
    void *sc;
    tid_slot_t slot;
    if (t == NULL || fn == NULL) return PORTS_OS_E_ARG;
    if (stack == NULL || !stack_bounds(stack, stack_size, &span)) return PORTS_OS_E_STACK;
    thread_rec_t rec = {fn, arg};
    memcpy(span.hi - OSAL_STACK_RESERVE, &rec, sizeof rec);
    const osal_sys_t *s = sys_of(ctx, &sc);
    ports_os_err_t st = create_on(s, sc, &slot, span);
    if (st != PORTS_OS_OK) return st;
    memcpy(t->opaque_, slot.b, OSAL_TID_SIZE);
    t->opaque_[STARTED_AT] = 1;
    return PORTS_OS_OK;
}

static ports_os_err_t op_thread_join(void *ctx, ports_thread_t *t) {
    if (t == NULL || t->opaque_[STARTED_AT] == 0) {
        return PORTS_OS_E_ARG;
    }
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    tid_slot_t slot;
    memcpy(slot.b, t->opaque_, OSAL_TID_SIZE);
    int rc = s->thread_join(sc, &slot);
    if (rc == ESRCH || rc == EDEADLK) {
        return PORTS_OS_E_ARG;
    }
    if (rc != 0) {
        return map_g(rc);
    }
    memset(t->opaque_, 0, sizeof t->opaque_);
    return PORTS_OS_OK;
}

static ports_os_err_t mutex_init_pi(const osal_sys_t *s, void *sc, ports_mutex_t *m, bool *got_pi) {
    osal_attr_t attr;
    int rc = s->mutexattr_init(sc, &attr);
    if (rc != 0) {
        return map_g(rc);
    }
    *got_pi = s->mutexattr_setprotocol_inherit(sc, &attr) == 0;
    rc = s->mutex_init(sc, m, &attr);
    (void)s->mutexattr_destroy(sc, &attr);
    return map_status(rc);
}

static ports_os_err_t mutex_init_with(void *ctx, ports_mutex_t *m, bool want_pi, bool *got_pi) {
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    if (want_pi) {
        return mutex_init_pi(s, sc, m, got_pi);
    }
    return map_status(s->mutex_init(sc, m, NULL));
}

static ports_os_err_t op_mutex_init(void *ctx, ports_mutex_t *m, bool want_prio_inherit, bool *inherited) {
    if (m == NULL) {
        return PORTS_OS_E_ARG;
    }
    ports_mutex_t saved = *m;
    bool got_pi = false;
    ports_os_err_t st = mutex_init_with(ctx, m, want_prio_inherit, &got_pi);
    if (st != PORTS_OS_OK) {
        *m = saved;
        return st;
    }
    if (inherited != NULL) {
        *inherited = got_pi;
    }
    return PORTS_OS_OK;
}

static ports_os_err_t op_mutex_lock(void *ctx, ports_mutex_t *m) {
    if (m == NULL) {
        return PORTS_OS_E_ARG;
    }
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    return map_status(s->mutex_lock(sc, m));
}

static ports_os_err_t op_mutex_unlock(void *ctx, ports_mutex_t *m) {
    if (m == NULL) {
        return PORTS_OS_E_ARG;
    }
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    int rc = s->mutex_unlock(sc, m);
    return rc == EPERM ? PORTS_OS_E_ARG : map_status(rc);
}

static ports_os_err_t op_mutex_destroy(void *ctx, ports_mutex_t *m) {
    if (m == NULL) {
        return PORTS_OS_E_ARG;
    }
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    return map_status(s->mutex_destroy(sc, m));
}

static int cond_init_on(const osal_sys_t *s, void *sc, ports_cond_t *c, osal_attr_t *attr) {
    int rc = s->condattr_setclock_monotonic(sc, attr);
    if (rc == 0) {
        rc = s->cond_init(sc, c, attr);
    }
    (void)s->condattr_destroy(sc, attr);
    return rc;
}

static ports_os_err_t op_cond_init(void *ctx, ports_cond_t *c) {
    if (c == NULL) {
        return PORTS_OS_E_ARG;
    }
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    osal_attr_t attr;
    int rc = s->condattr_init(sc, &attr);
    if (rc != 0) {
        return map_g(rc);
    }
    ports_cond_t saved = *c;
    rc = cond_init_on(s, sc, c, &attr);
    if (rc != 0) {
        *c = saved;
    }
    return map_status(rc);
}

static ports_os_err_t op_cond_wait_until(void *ctx, ports_cond_t *c, ports_mutex_t *m, uint64_t deadline_ms) {
    if (c == NULL || m == NULL) {
        return PORTS_OS_E_ARG;
    }
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    int rc;
    if (deadline_ms == PORTS_NO_DEADLINE) {
        rc = s->cond_wait(sc, c, m);
    } else {
        osal_deadline_t dl = {
            (int64_t)(deadline_ms / CORE_MILLIS_PER_SECOND),
            (int64_t)(deadline_ms % CORE_MILLIS_PER_SECOND) * CORE_NANOS_PER_MILLI,
        };
        rc = s->cond_timedwait(sc, c, m, dl);
    }
    return rc == EINTR ? PORTS_OS_OK : map_status(rc);
}

static ports_os_err_t op_cond_signal(void *ctx, ports_cond_t *c) {
    if (c == NULL) {
        return PORTS_OS_E_ARG;
    }
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    return map_status(s->cond_signal(sc, c));
}

static ports_os_err_t op_cond_broadcast(void *ctx, ports_cond_t *c) {
    if (c == NULL) {
        return PORTS_OS_E_ARG;
    }
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    return map_status(s->cond_broadcast(sc, c));
}

static ports_os_err_t op_cond_destroy(void *ctx, ports_cond_t *c) {
    if (c == NULL) {
        return PORTS_OS_E_ARG;
    }
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    return map_status(s->cond_destroy(sc, c));
}

static ports_os_err_t apply_fifo(const osal_sys_t *s, void *sc, int32_t value) {
    if (value < 1 || value > FIFO_PRIORITY_MOST) {
        return PORTS_OS_E_ARG;
    }
    int cur;
    int rc = s->rt_prio_get(sc, &cur);
    if (rc != 0) {
        return map_g(rc);
    }
    if (cur > value) {
        return PORTS_OS_E_PERM;
    }
    return map_status(s->rt_prio_set_fifo(sc, (int)value));
}

static ports_os_err_t apply_nice(const osal_sys_t *s, void *sc, int32_t value) {
    if (value < NICE_LEAST || value > NICE_MOST) {
        return PORTS_OS_E_ARG;
    }
    osal_nice cur;
    int rc = s->nice_get(sc, &cur);
    if (rc != 0) {
        return map_g(rc);
    }
    if (value > cur.value) {
        return PORTS_OS_E_PERM;
    }
    if (value == cur.value) {
        return PORTS_OS_OK;
    }
    return map_status(s->nice_set(sc, (int)value));
}

static ports_os_err_t op_thread_prio_apply(void *ctx, const ports_os_prio_ask_t *ask) {
    if (ask == NULL) {
        return PORTS_OS_E_ARG;
    }
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    switch (ask->kind) {
    case PORTS_OS_PRIO_FIFO:
        return apply_fifo(s, sc, ask->value);
    case PORTS_OS_PRIO_NICE:
        return apply_nice(s, sc, ask->value);
    case PORTS_OS_PRIO_QOS_UI:
        return PORTS_OS_E_UNSUPPORTED;
    default:
        return PORTS_OS_E_ARG;
    }
}

static ports_os_err_t op_thread_nice(void *ctx, int32_t *nice) {
    if (nice == NULL) {
        return PORTS_OS_E_ARG;
    }
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    osal_nice cur;
    int rc = s->nice_get(sc, &cur);
    if (rc != 0) {
        return map_g(rc);
    }
    *nice = cur.value;
    return PORTS_OS_OK;
}

static ports_os_err_t map_mlock(int e) {
    switch (e) {
    case ENOSYS:
    case ENOTSUP:
#if EOPNOTSUPP != ENOTSUP
    case EOPNOTSUPP:
#endif
        return PORTS_OS_E_UNSUPPORTED;
    case EPERM:
    case EACCES:
    case ENOMEM:
    case EAGAIN:
        return PORTS_OS_E_PERM;
    default:
        return PORTS_OS_E_FAIL;
    }
}

static ports_os_err_t op_mem_lock(void *ctx) {
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    int rc = s->mlockall(sc, MCL_CURRENT | MCL_FUTURE);
    if (rc != 0) {
        return map_mlock(rc);
    }
    s->stack_prefault(sc, OSAL_PREFAULT_BYTES);
    return PORTS_OS_OK;
}

static const ports_osal_ops_t k_ops = {
    op_thread_start, op_thread_join,  op_thread_prio_apply, op_thread_nice, op_mutex_init,
    op_mutex_lock,   op_mutex_unlock, op_mutex_destroy,     op_cond_init,   op_cond_wait_until,
    op_cond_signal,  op_cond_broadcast, op_cond_destroy,    op_mem_lock,
};

static const ports_osal_t k_real = {&k_ops, NULL};

const ports_osal_t *osal_port(void) { return &k_real; }

static bool table_complete(const osal_sys_t *sys) {
    const unsigned char *p = (const unsigned char *)sys;
    for (size_t i = 0; i < sizeof *sys; i += sizeof(uintptr_t)) {
        uintptr_t w;
        memcpy(&w, p + i, sizeof w);
        if (w == 0) {
            return false;
        }
    }
    return true;
}

ports_osal_t osal_port_over(osal_t *o, const osal_sys_t *sys, void *sys_ctx) {
    ports_osal_t none = {NULL, NULL};
    if (o == NULL || sys == NULL || !table_complete(sys)) {
        return none;
    }
    o->sys = sys;
    o->sys_ctx = sys_ctx;
    ports_osal_t p = {&k_ops, o};
    return p;
}
