#include <errno.h>
#include <stdint.h>
#include <string.h>

#include "lib/io/osal/tests/osal_kit.h"

static void noop_fn(void *arg) { (void)arg; }

static int g_fn_calls;
static void *g_fn_arg;
static void count_fn(void *arg) {
    g_fn_calls++;
    g_fn_arg = arg;
}

_Alignas(64) static unsigned char g_stk[40000];

static void fill_thread(ports_thread_t *th) { memset(th, 0x5A, sizeof *th); }
static bool thread_untouched(const ports_thread_t *th) { return osal_bytes_are(th->opaque_, sizeof th->opaque_, 0x5A); }

static bool ops_thread_mutex_complete(const ports_osal_ops_t *ops) {
    return ops->thread_start != NULL && ops->thread_join != NULL && ops->thread_prio_apply != NULL &&
           ops->thread_nice != NULL && ops->mutex_init != NULL && ops->mutex_lock != NULL &&
           ops->mutex_unlock != NULL && ops->mutex_destroy != NULL;
}

static bool ops_cond_mem_complete(const ports_osal_ops_t *ops) {
    return ops->cond_init != NULL && ops->cond_wait_until != NULL && ops->cond_signal != NULL &&
           ops->cond_broadcast != NULL && ops->cond_destroy != NULL && ops->mem_lock != NULL;
}

static bool ops_complete(const ports_osal_ops_t *ops) {
    return ops_thread_mutex_complete(ops) && ops_cond_mem_complete(ops);
}

static bool sys_thread_complete(const osal_sys_t *s) {
    return s->attr_init != NULL && s->attr_destroy != NULL && s->attr_setstack != NULL &&
           s->thread_create != NULL && s->thread_join != NULL;
}

static bool sys_mutex_complete(const osal_sys_t *s) {
    return s->mutexattr_init != NULL && s->mutexattr_destroy != NULL &&
           s->mutexattr_setprotocol_inherit != NULL && s->mutex_init != NULL && s->mutex_lock != NULL &&
           s->mutex_unlock != NULL && s->mutex_destroy != NULL;
}

static bool sys_cond_complete(const osal_sys_t *s) {
    return s->condattr_init != NULL && s->condattr_destroy != NULL && s->condattr_setclock_monotonic != NULL &&
           s->cond_init != NULL && s->cond_wait != NULL && s->cond_timedwait != NULL &&
           s->cond_signal != NULL && s->cond_broadcast != NULL && s->cond_destroy != NULL;
}

static bool sys_prio_mem_complete(const osal_sys_t *s) {
    return s->rt_prio_get != NULL && s->rt_prio_set_fifo != NULL && s->nice_get != NULL &&
           s->nice_set != NULL && s->mlockall != NULL && s->stack_prefault != NULL;
}

static bool sys_complete(const osal_sys_t *s) {
    return sys_thread_complete(s) && sys_mutex_complete(s) && sys_cond_complete(s) && sys_prio_mem_complete(s);
}

static void check_port_over_nulls(ctest_t *t, osal_t *o) {
    static osal_sys_t bad;
    bad = osal_fake_sys;
    CHECK(t, osal_port_over(NULL, &osal_fake_sys, &osal_fake).ops == NULL);
    ports_osal_t p = osal_port_over(o, NULL, &osal_fake);
    CHECK(t, p.ops == NULL && p.ctx == NULL);
    CHECK(t, osal_bytes_are(o, sizeof *o, 0x5A));
    bad.attr_init = NULL;
    CHECK(t, osal_port_over(o, &bad, &osal_fake).ops == NULL);
    bad = osal_fake_sys;
    bad.stack_prefault = NULL;
    CHECK(t, osal_port_over(o, &bad, &osal_fake).ops == NULL);
    bad = osal_fake_sys;
    bad.cond_timedwait = NULL;
    CHECK(t, osal_port_over(o, &bad, &osal_fake).ops == NULL);
    CHECK(t, osal_bytes_are(o, sizeof *o, 0x5A));
}

static void t_port_over_validates_and_shares_ops(ctest_t *t) {
    osal_t o;
    memset(&osal_fake, 0, sizeof osal_fake);
    memset(&o, 0x5A, sizeof o);
    check_port_over_nulls(t, &o);
    ports_osal_t p = osal_port_over(&o, &osal_fake_sys, &osal_fake);
    CHECK(t, p.ops != NULL && p.ctx == (void *)&o);
    CHECK(t, p.ops == osal_port()->ops);
    CHECK_EQ_U64(t, osal_fake.n, 0);
    CHECK(t, p.ops != NULL && ops_complete(p.ops));
}

static void t_port_over_accepts_a_complete_table_followed_by_a_zero_word(ctest_t *t) {
    static struct {
        osal_sys_t t;
        uintptr_t zero;
    } s;
    static osal_t o;
    s.t = osal_fake_sys;
    s.zero = 0;
    memset(&osal_fake, 0, sizeof osal_fake);
    ports_osal_t p = osal_port_over(&o, &s.t, &osal_fake);
    CHECK(t, p.ops != NULL && p.ctx == (void *)&o && p.ops == osal_port()->ops);
    CHECK_EQ_I64(t, p.ops != NULL ? p.ops->mutex_lock(p.ctx, &(ports_mutex_t){{0}}) : PORTS_OS_E_FAIL, PORTS_OS_OK);
    CHECK_EQ_U64(t, osal_fake.n, 1);
}

static void check_real_table_nice(ctest_t *t, const ports_osal_t *r) {
    CHECK(t, osal_port_over(&osal_obj, &osal_sys_libc, NULL).ops == r->ops);
    osal_nice nice = {99};
    CHECK_EQ_I64(t, osal_sys_libc.nice_get(NULL, &nice), 0);
    CHECK(t, nice.value >= -20 && nice.value <= 19);
}

static void t_real_table_is_complete_and_stable(ctest_t *t) {
    const ports_osal_t *r = osal_port();
    CHECK(t, r != NULL && r == osal_port());
    if (r == NULL || r->ops == NULL) {
        CHECK(t, r != NULL && r->ops != NULL);
        return;
    }
    CHECK(t, r->ctx == NULL && ops_complete(r->ops) && sys_complete(&osal_sys_libc));
    check_real_table_nice(t, r);
}

static void check_aligned_entry(ctest_t *t) {
    CHECK(t, osal_fake.log[0].p0 != 0);
    CHECK(t, osal_fake.log[1].p0 == osal_fake.log[0].p0 && osal_fake.log[2].p1 == osal_fake.log[0].p0);
    CHECK(t, osal_fake.log[3].p0 == osal_fake.log[0].p0 && osal_fake.log[1].p1 == (uintptr_t)g_stk);
    CHECK_EQ_I64(t, osal_fake.log[1].a, 20000 - (int64_t)OSAL_STACK_RESERVE);
    CHECK(t, osal_fake.entry_arg == (void *)(g_stk + 20000 - OSAL_STACK_RESERVE));
    CHECK(t, osal_fake.log[2].a == (int64_t)(uintptr_t)osal_fake.entry_arg && osal_fake.entry != NULL);
}

static void check_aligned_geometry(ctest_t *t) {
    ports_thread_t th;
    osal_setup(t);
    fill_thread(&th);
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, &th, (ports_stack_t){g_stk, 20000}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_OK);
    OSAL_SEQ(t, OP_ATTR_INIT, OP_ATTR_SETSTACK, OP_THREAD_CREATE, OP_ATTR_DESTROY);
    check_aligned_entry(t);
    CHECK(t, !thread_untouched(&th) && g_fn_calls == 0);
}

static void t_thread_start_seam_calls_and_stack_geometry(ctest_t *t) {
    ports_thread_t th;
    check_aligned_geometry(t);
    osal_setup(t);
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, &th, (ports_stack_t){g_stk + 3, 20001}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_OK);
    OSAL_SEQ(t, OP_ATTR_INIT, OP_ATTR_SETSTACK, OP_THREAD_CREATE, OP_ATTR_DESTROY);
    CHECK(t, osal_fake.log[1].p1 == (uintptr_t)(g_stk + 16));
    CHECK_EQ_I64(t, osal_fake.log[1].a, 20000 - 16 - (int64_t)OSAL_STACK_RESERVE);
    CHECK(t, osal_fake.entry_arg == (void *)(g_stk + 20000 - OSAL_STACK_RESERVE));
    osal_setup(t);
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, &th, (ports_stack_t){g_stk + 32, 20015}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_OK);
    CHECK(t, osal_fake.log[1].p1 == (uintptr_t)(g_stk + 32));
    CHECK_EQ_I64(t, osal_fake.log[1].a, 20000 - (int64_t)OSAL_STACK_RESERVE);
    CHECK(t, osal_fake.entry_arg == (void *)(g_stk + 20032 - OSAL_STACK_RESERVE));
}

static void t_thread_start_entry_runs_fn_with_arg_once(ctest_t *t) {
    ports_thread_t th;
    int token = 0;
    osal_setup(t);
    osal_fake.run_entry = 1;
    g_fn_calls = 0;
    g_fn_arg = NULL;
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, &th, (ports_stack_t){g_stk, 20000}, (ports_thread_run_t){count_fn, &token}), PORTS_OS_OK);
    CHECK_EQ_I64(t, g_fn_calls, 1);
    CHECK(t, g_fn_arg == (void *)&token && osal_fake.entry_ret == NULL);
    osal_setup(t);
    osal_fake.run_entry = 1;
    g_fn_calls = 0;
    g_fn_arg = &token;
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, &th, (ports_stack_t){g_stk, 20000}, (ports_thread_run_t){count_fn, NULL}), PORTS_OS_OK);
    CHECK_EQ_I64(t, g_fn_calls, 1);
    CHECK(t, g_fn_arg == NULL);
}

static void check_stack_boundaries(ctest_t *t, ports_thread_t *th, size_t min) {
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, th, (ports_stack_t){g_stk, min}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_OK);
    CHECK_EQ_I64(t, osal_fake.log[1].a, OSAL_STACK_MIN);
    osal_setup(t);
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, th, (ports_stack_t){g_stk + 1, min + 15}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_OK);
    CHECK_EQ_I64(t, osal_fake.log[1].a, OSAL_STACK_MIN);
    CHECK(t, osal_fake.log[1].p1 == (uintptr_t)(g_stk + 16));
    osal_setup(t);
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, th, (ports_stack_t){g_stk, min + 15}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_OK);
    CHECK_EQ_I64(t, osal_fake.log[1].a, OSAL_STACK_MIN);
    osal_setup(t);
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, th, (ports_stack_t){g_stk + 2, min + 13}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_E_STACK);
    CHECK_EQ_U64(t, osal_fake.n, 0);
}

static void t_thread_start_checks_arguments_and_stack_size(ctest_t *t) {
    ports_thread_t th;
    const size_t min = OSAL_STACK_MIN + OSAL_STACK_RESERVE;
    osal_setup(t);
    fill_thread(&th);
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, NULL, (ports_stack_t){g_stk, 20000}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, &th, (ports_stack_t){g_stk, 20000}, (ports_thread_run_t){NULL, NULL}), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, &th, (ports_stack_t){NULL, 20000}, (ports_thread_run_t){NULL, NULL}), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, &th, (ports_stack_t){NULL, 20000}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_E_STACK);
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, &th, (ports_stack_t){g_stk, 0}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_E_STACK);
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, &th, (ports_stack_t){g_stk, 5}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_E_STACK);
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, &th, (ports_stack_t){g_stk + 1, 5}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_E_STACK);
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, &th, (ports_stack_t){g_stk, min - 1}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_E_STACK);
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, &th, (ports_stack_t){g_stk, OSAL_STACK_MIN}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_E_STACK);
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, &th, (ports_stack_t){g_stk + 1, min + 14}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_E_STACK);
    CHECK_EQ_U64(t, osal_fake.n, 0);
    CHECK(t, thread_untouched(&th));
    check_stack_boundaries(t, &th, min);
}

static ports_os_err_t create_answer(emap_t entry) { return entry.e == EINVAL ? PORTS_OS_E_STACK : entry.r; }

static void check_start_failure_entry(ctest_t *t, emap_t entry) {
    ports_thread_t th;
    osal_setup(t);
    fill_thread(&th);
    osal_fake.err[OP_ATTR_INIT] = entry.e;
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, &th, (ports_stack_t){g_stk, 20000}, (ports_thread_run_t){noop_fn, NULL}), entry.r);
    OSAL_SEQ(t, OP_ATTR_INIT);
    CHECK(t, thread_untouched(&th));
    osal_setup(t);
    fill_thread(&th);
    osal_fake.err[OP_ATTR_SETSTACK] = entry.e;
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, &th, (ports_stack_t){g_stk, 20000}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_E_STACK);
    OSAL_SEQ(t, OP_ATTR_INIT, OP_ATTR_SETSTACK, OP_ATTR_DESTROY);
    CHECK(t, thread_untouched(&th));
    osal_setup(t);
    fill_thread(&th);
    osal_fake.err[OP_THREAD_CREATE] = entry.e;
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, &th, (ports_stack_t){g_stk, 20000}, (ports_thread_run_t){noop_fn, NULL}), create_answer(entry));
    OSAL_SEQ(t, OP_ATTR_INIT, OP_ATTR_SETSTACK, OP_THREAD_CREATE, OP_ATTR_DESTROY);
    CHECK(t, thread_untouched(&th));
}

static void t_thread_start_error_at_each_seam_call(ctest_t *t) {
    ports_thread_t th;
    for (size_t i = 0; i < OSAL_ARR_LEN(osal_map_g); i++) {
        check_start_failure_entry(t, osal_map_g[i]);
    }
    for (size_t i = 0; i < OSAL_ARR_LEN(osal_map_g); i++) {
        osal_setup(t);
        fill_thread(&th);
        osal_fake.err[OP_ATTR_DESTROY] = osal_map_g[i].e;
        CHECK_EQ_I64(t, OSAL_CALL(thread_start, &th, (ports_stack_t){g_stk, 20000}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_OK);
        OSAL_SEQ(t, OP_ATTR_INIT, OP_ATTR_SETSTACK, OP_THREAD_CREATE, OP_ATTR_DESTROY);
        CHECK(t, !thread_untouched(&th));
        CHECK_EQ_I64(t, OSAL_CALL(thread_join, &th), PORTS_OS_OK);
    }
    osal_setup(t);
    osal_fake.err[OP_ATTR_SETSTACK] = EINVAL;
    osal_fake.err[OP_ATTR_DESTROY] = EIO;
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, &th, (ports_stack_t){g_stk, 20000}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_E_STACK);
    osal_setup(t);
    osal_fake.err[OP_THREAD_CREATE] = EAGAIN;
    osal_fake.err[OP_ATTR_DESTROY] = EIO;
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, &th, (ports_stack_t){g_stk, 20000}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_E_RESOURCE);
}

static void t_thread_join_makes_one_seam_call_with_the_created_id(ctest_t *t) {
    ports_thread_t a, b;
    unsigned char id_a[OSAL_TID_SIZE], id_b[OSAL_TID_SIZE];
    osal_setup(t);
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, &a, (ports_stack_t){g_stk, 20000}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_OK);
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, &b, (ports_stack_t){g_stk + 20000, 20000}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_OK);
    CHECK_EQ_U64(t, osal_fake.next_tid, 2);
    for (unsigned i = 0; i < 8; i++) {
        id_a[i] = (unsigned char)((uint64_t)1 >> (8u * i));
        id_a[8 + i] = (unsigned char)(0xA0u + 1u + i);
        id_b[i] = (unsigned char)((uint64_t)2 >> (8u * i));
        id_b[8 + i] = (unsigned char)(0xA0u + 2u + i);
    }
    osal_clear_log();
    CHECK_EQ_I64(t, OSAL_CALL(thread_join, &b), PORTS_OS_OK);
    OSAL_SEQ(t, OP_THREAD_JOIN);
    CHECK_EQ_MEM(t, osal_fake.join_seen, OSAL_TID_SIZE, id_b, OSAL_TID_SIZE);
    osal_clear_log();
    CHECK_EQ_I64(t, OSAL_CALL(thread_join, &a), PORTS_OS_OK);
    OSAL_SEQ(t, OP_THREAD_JOIN);
    CHECK_EQ_MEM(t, osal_fake.join_seen, OSAL_TID_SIZE, id_a, OSAL_TID_SIZE);
}

static void t_thread_join_twice_unstarted_and_null_are_arg(ctest_t *t) {
    ports_thread_t th, zero;
    osal_setup(t);
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, &th, (ports_stack_t){g_stk, 20000}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_OK);
    CHECK_EQ_I64(t, OSAL_CALL(thread_join, &th), PORTS_OS_OK);
    osal_clear_log();
    CHECK_EQ_I64(t, OSAL_CALL(thread_join, &th), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, OSAL_CALL(thread_join, &th), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, osal_fake.n, 0);
    memset(&zero, 0, sizeof zero);
    CHECK_EQ_I64(t, OSAL_CALL(thread_join, &zero), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, OSAL_CALL(thread_join, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, osal_fake.n, 0);
    CHECK_EQ_I64(t, OSAL_CALL(thread_start, &th, (ports_stack_t){g_stk, 20000}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_OK);
    CHECK_EQ_I64(t, OSAL_CALL(thread_join, &th), PORTS_OS_OK);
    CHECK_EQ_I64(t, OSAL_CALL(thread_join, &th), PORTS_OS_E_ARG);
}

static void t_thread_join_error_mapping_and_handle_stays_started(ctest_t *t) {
    ports_thread_t th;
    static const emap_t extra[] = {{ESRCH, PORTS_OS_E_ARG}, {EDEADLK, PORTS_OS_E_ARG}};
    for (size_t i = 0; i < OSAL_ARR_LEN(osal_map_g) + OSAL_ARR_LEN(extra); i++) {
        emap_t m = i < OSAL_ARR_LEN(osal_map_g) ? osal_map_g[i] : extra[i - OSAL_ARR_LEN(osal_map_g)];
        if (i < OSAL_ARR_LEN(osal_map_g) && osal_map_g[i].e == EDEADLK) {
            m = extra[1];
        }
        osal_setup(t);
        CHECK_EQ_I64(t, OSAL_CALL(thread_start, &th, (ports_stack_t){g_stk, 20000}, (ports_thread_run_t){noop_fn, NULL}), PORTS_OS_OK);
        osal_clear_log();
        osal_fake.err[OP_THREAD_JOIN] = m.e;
        CHECK_EQ_I64(t, OSAL_CALL(thread_join, &th), m.r);
        OSAL_SEQ(t, OP_THREAD_JOIN);
        osal_clear_log();
        osal_fake.err[OP_THREAD_JOIN] = 0;
        CHECK_EQ_I64(t, OSAL_CALL(thread_join, &th), PORTS_OS_OK);
        OSAL_SEQ(t, OP_THREAD_JOIN);
        CHECK_EQ_I64(t, OSAL_CALL(thread_join, &th), PORTS_OS_E_ARG);
    }
}

CTEST_SUITE("osal",
    {"port_over_validates_and_shares_ops", t_port_over_validates_and_shares_ops},
    {"port_over_accepts_a_complete_table_followed_by_a_zero_word",
     t_port_over_accepts_a_complete_table_followed_by_a_zero_word},
    {"real_table_is_complete_and_stable", t_real_table_is_complete_and_stable},
    {"thread_start_seam_calls_and_stack_geometry", t_thread_start_seam_calls_and_stack_geometry},
    {"thread_start_entry_runs_fn_with_arg_once", t_thread_start_entry_runs_fn_with_arg_once},
    {"thread_start_checks_arguments_and_stack_size", t_thread_start_checks_arguments_and_stack_size},
    {"thread_start_error_at_each_seam_call", t_thread_start_error_at_each_seam_call},
    {"thread_join_makes_one_seam_call_with_the_created_id", t_thread_join_makes_one_seam_call_with_the_created_id},
    {"thread_join_twice_unstarted_and_null_are_arg", t_thread_join_twice_unstarted_and_null_are_arg},
    {"thread_join_error_mapping_and_handle_stays_started", t_thread_join_error_mapping_and_handle_stays_started})
