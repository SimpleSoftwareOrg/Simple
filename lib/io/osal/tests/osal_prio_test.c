#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <sys/mman.h>

#include "lib/io/osal/tests/osal_kit.h"

static ports_os_err_t prio(ports_os_prio_kind_t k, int32_t v) {
    ports_os_prio_ask_t a = {k, v};
    return osal_port_test.ops->thread_prio_apply(osal_port_test.ctx, &a);
}

static void t_prio_fifo_sequence(ctest_t *t) {
    static const struct {
        int cur, val;
    } v[] = {{0, 1}, {0, 99}, {0, 50}, {10, 20}, {50, 50}, {1, 1}, {98, 99}};
    for (size_t i = 0; i < OSAL_ARR_LEN(v); i++) {
        osal_setup(t);
        osal_fake.rt_cur = v[i].cur;
        osal_fake.rt_set = -1;
        CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_FIFO, v[i].val), PORTS_OS_OK);
        OSAL_SEQ(t, OP_RT_GET, OP_RT_SET);
        CHECK_EQ_I64(t, osal_fake.rt_set, v[i].val);
    }
}

static void t_prio_fifo_range_is_one_to_ninety_nine(ctest_t *t) {
    static const int32_t bad[] = {0, -1, 100, 101, 1000, INT32_MIN, INT32_MAX};
    osal_setup(t);
    for (size_t i = 0; i < OSAL_ARR_LEN(bad); i++) {
        CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_FIFO, bad[i]), PORTS_OS_E_ARG);
    }
    CHECK_EQ_U64(t, osal_fake.n, 0);
    CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_FIFO, 1), PORTS_OS_OK);
    CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_FIFO, 99), PORTS_OS_OK);
}

static void t_prio_fifo_never_lowers(ctest_t *t) {
    static const struct {
        int cur, val;
    } v[] = {{50, 10}, {2, 1}, {99, 98}, {99, 1}};
    for (size_t i = 0; i < OSAL_ARR_LEN(v); i++) {
        osal_setup(t);
        osal_fake.rt_cur = v[i].cur;
        CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_FIFO, v[i].val), PORTS_OS_E_PERM);
        OSAL_SEQ(t, OP_RT_GET);
    }
}

static void t_prio_fifo_error_at_each_seam_call(ctest_t *t) {
    for (size_t i = 0; i < OSAL_ARR_LEN(osal_map_g); i++) {
        osal_setup(t);
        osal_fake.err[OP_RT_GET] = osal_map_g[i].e;
        CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_FIFO, 5), osal_map_g[i].r);
        OSAL_SEQ(t, OP_RT_GET);
        osal_setup(t);
        osal_fake.err[OP_RT_SET] = osal_map_g[i].e;
        CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_FIFO, 5), osal_map_g[i].r);
        OSAL_SEQ(t, OP_RT_GET, OP_RT_SET);
    }
}

static void t_prio_nice_sequence_and_equal_value(ctest_t *t) {
    static const struct {
        int cur, val;
        bool sets;
    } v[] = {{0, -10, true}, {0, -20, true}, {19, -20, true}, {-5, -6, true}, {5, 4, true}, {0, 0, false},
             {-5, -5, false}, {19, 19, false}, {-20, -20, false}};
    for (size_t i = 0; i < OSAL_ARR_LEN(v); i++) {
        osal_setup(t);
        osal_fake.nice_cur = v[i].cur;
        osal_fake.nice_set = 1234;
        CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_NICE, v[i].val), PORTS_OS_OK);
        if (v[i].sets) {
            OSAL_SEQ(t, OP_NICE_GET, OP_NICE_SET);
            CHECK_EQ_I64(t, osal_fake.nice_set, v[i].val);
        } else {
            OSAL_SEQ(t, OP_NICE_GET);
            CHECK_EQ_I64(t, osal_fake.nice_set, 1234);
        }
    }
}

static void t_prio_nice_never_lowers(ctest_t *t) {
    static const struct {
        int cur, val;
    } v[] = {{0, 19}, {0, 1}, {-5, -4}, {5, 6}, {-20, 19}, {18, 19}};
    for (size_t i = 0; i < OSAL_ARR_LEN(v); i++) {
        osal_setup(t);
        osal_fake.nice_cur = v[i].cur;
        CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_NICE, v[i].val), PORTS_OS_E_PERM);
        OSAL_SEQ(t, OP_NICE_GET);
    }
}

static void t_prio_nice_range_is_minus_twenty_to_nineteen(ctest_t *t) {
    static const int32_t bad[] = {20, 21, 100, -21, -22, -1000, INT32_MIN, INT32_MAX};
    osal_setup(t);
    for (size_t i = 0; i < OSAL_ARR_LEN(bad); i++) {
        CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_NICE, bad[i]), PORTS_OS_E_ARG);
    }
    CHECK_EQ_U64(t, osal_fake.n, 0);
    osal_fake.nice_cur = 19;
    CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_NICE, -20), PORTS_OS_OK);
    CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_NICE, 19), PORTS_OS_OK);
    osal_fake.nice_cur = 18;
    CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_NICE, 19), PORTS_OS_E_PERM);
}

static void t_prio_nice_error_at_each_seam_call(ctest_t *t) {
    for (size_t i = 0; i < OSAL_ARR_LEN(osal_map_g); i++) {
        osal_setup(t);
        osal_fake.err[OP_NICE_GET] = osal_map_g[i].e;
        CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_NICE, -5), osal_map_g[i].r);
        OSAL_SEQ(t, OP_NICE_GET);
        osal_setup(t);
        osal_fake.err[OP_NICE_SET] = osal_map_g[i].e;
        CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_NICE, -5), osal_map_g[i].r);
        OSAL_SEQ(t, OP_NICE_GET, OP_NICE_SET);
    }
}

static void t_prio_qos_ui_unsupported_and_bad_asks(ctest_t *t) {
    ports_os_prio_ask_t a;
    osal_setup(t);
    CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_QOS_UI, 0), PORTS_OS_E_UNSUPPORTED);
    CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_QOS_UI, 7), PORTS_OS_E_UNSUPPORTED);
    a.kind = (ports_os_prio_kind_t)3;
    a.value = 1;
    CHECK_EQ_I64(t, osal_port_test.ops->thread_prio_apply(osal_port_test.ctx, &a), PORTS_OS_E_ARG);
    a.kind = (ports_os_prio_kind_t)99;
    CHECK_EQ_I64(t, osal_port_test.ops->thread_prio_apply(osal_port_test.ctx, &a), PORTS_OS_E_ARG);
    a.kind = (ports_os_prio_kind_t)-1;
    CHECK_EQ_I64(t, osal_port_test.ops->thread_prio_apply(osal_port_test.ctx, &a), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, osal_port_test.ops->thread_prio_apply(osal_port_test.ctx, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, osal_fake.n, 0);
}

static void t_thread_nice_reads_the_seam_and_leaves_outputs_on_error(ctest_t *t) {
    static const int vals[] = {0, -3, 19, -20, 7};
    int32_t n;
    for (size_t i = 0; i < OSAL_ARR_LEN(vals); i++) {
        osal_setup(t);
        osal_fake.nice_cur = vals[i];
        n = 77;
        CHECK_EQ_I64(t, OSAL_CALL(thread_nice, &n), PORTS_OS_OK);
        CHECK_EQ_I64(t, n, vals[i]);
        OSAL_SEQ(t, OP_NICE_GET);
    }
    for (size_t i = 0; i < OSAL_ARR_LEN(osal_map_g); i++) {
        osal_setup(t);
        osal_fake.err[OP_NICE_GET] = osal_map_g[i].e;
        n = 77;
        CHECK_EQ_I64(t, OSAL_CALL(thread_nice, &n), osal_map_g[i].r);
        CHECK_EQ_I64(t, n, 77);
        OSAL_SEQ(t, OP_NICE_GET);
    }
    osal_setup(t);
    CHECK_EQ_I64(t, OSAL_CALL(thread_nice, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, osal_fake.n, 0);
}

static void t_mem_lock_locks_then_prefaults(ctest_t *t) {
    osal_setup(t);
    CHECK_EQ_I64(t, osal_port_test.ops->mem_lock(osal_port_test.ctx), PORTS_OS_OK);
    OSAL_SEQ(t, OP_MLOCKALL, OP_PREFAULT);
    CHECK_EQ_I64(t, osal_fake.mlock_flags, MCL_CURRENT | MCL_FUTURE);
    CHECK_EQ_U64(t, osal_fake.prefault_bytes, OSAL_PREFAULT_BYTES);
}

static void t_mem_lock_error_skips_the_prefault_and_maps(ctest_t *t) {
    static const emap_t r[] = {
        {ENOSYS, PORTS_OS_E_UNSUPPORTED}, {ENOTSUP, PORTS_OS_E_UNSUPPORTED}, {EPERM, PORTS_OS_E_PERM},
        {EACCES, PORTS_OS_E_PERM},        {ENOMEM, PORTS_OS_E_PERM},         {EAGAIN, PORTS_OS_E_PERM},
        {EINVAL, PORTS_OS_E_FAIL},        {EIO, PORTS_OS_E_FAIL},            {EINTR, PORTS_OS_E_FAIL},
    };
    for (size_t i = 0; i < OSAL_ARR_LEN(r); i++) {
        osal_setup(t);
        osal_fake.err[OP_MLOCKALL] = r[i].e;
        CHECK_EQ_I64(t, osal_port_test.ops->mem_lock(osal_port_test.ctx), r[i].r);
        OSAL_SEQ(t, OP_MLOCKALL);
        CHECK_EQ_U64(t, osal_fake.prefault_bytes, 0);
    }
}

CTEST_SUITE("osal_prio",
    {"prio_fifo_sequence", t_prio_fifo_sequence},
    {"prio_fifo_range_is_one_to_ninety_nine", t_prio_fifo_range_is_one_to_ninety_nine},
    {"prio_fifo_never_lowers", t_prio_fifo_never_lowers},
    {"prio_fifo_error_at_each_seam_call", t_prio_fifo_error_at_each_seam_call},
    {"prio_nice_sequence_and_equal_value", t_prio_nice_sequence_and_equal_value},
    {"prio_nice_never_lowers", t_prio_nice_never_lowers},
    {"prio_nice_range_is_minus_twenty_to_nineteen", t_prio_nice_range_is_minus_twenty_to_nineteen},
    {"prio_nice_error_at_each_seam_call", t_prio_nice_error_at_each_seam_call},
    {"prio_qos_ui_unsupported_and_bad_asks", t_prio_qos_ui_unsupported_and_bad_asks},
    {"thread_nice_reads_the_seam_and_leaves_outputs_on_error", t_thread_nice_reads_the_seam_and_leaves_outputs_on_error},
    {"mem_lock_locks_then_prefaults", t_mem_lock_locks_then_prefaults},
    {"mem_lock_error_skips_the_prefault_and_maps", t_mem_lock_error_skips_the_prefault_and_maps})
