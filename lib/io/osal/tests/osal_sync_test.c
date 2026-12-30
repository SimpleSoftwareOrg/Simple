#include <errno.h>
#include <stdint.h>
#include <string.h>

#include "lib/io/osal/tests/osal_kit.h"

static void t_mutex_init_without_inheritance_is_one_seam_call(ctest_t *t) {
    ports_mutex_t m;
    bool inh = true;
    osal_setup(t);
    osal_fake.err[OP_MATTR_INIT] = EIO;
    osal_fake.err[OP_MATTR_PI] = EIO;
    osal_fake.err[OP_MATTR_DESTROY] = EIO;
    memset(&m, 0x5A, sizeof m);
    CHECK_EQ_I64(t, OSAL_CALL(mutex_init, &m, false, &inh), PORTS_OS_OK);
    OSAL_SEQ(t, OP_MUTEX_INIT);
    CHECK(t, osal_fake.log[0].p0 == (uintptr_t)&m);
    CHECK(t, osal_fake.log[0].p1 == 0 && !inh);
    osal_clear_log();
    CHECK_EQ_I64(t, OSAL_CALL(mutex_init, &m, false, NULL), PORTS_OS_OK);
    OSAL_SEQ(t, OP_MUTEX_INIT);
}

static void check_inheritance_log(ctest_t *t, const ports_mutex_t *m) {
    CHECK(t, osal_fake.log[0].p0 != 0);
    CHECK(t, osal_fake.log[1].p0 == osal_fake.log[0].p0 && osal_fake.log[2].p0 == (uintptr_t)m);
    CHECK(t, osal_fake.log[2].p1 == osal_fake.log[0].p0 && osal_fake.log[3].p0 == osal_fake.log[0].p0);
}

static void t_mutex_init_with_inheritance_sequence(ctest_t *t) {
    ports_mutex_t m;
    bool inh = false;
    osal_setup(t);
    CHECK_EQ_I64(t, OSAL_CALL(mutex_init, &m, true, &inh), PORTS_OS_OK);
    OSAL_SEQ(t, OP_MATTR_INIT, OP_MATTR_PI, OP_MUTEX_INIT, OP_MATTR_DESTROY);
    CHECK(t, inh);
    check_inheritance_log(t, &m);
    osal_clear_log();
    CHECK_EQ_I64(t, OSAL_CALL(mutex_init, &m, true, NULL), PORTS_OS_OK);
    OSAL_SEQ(t, OP_MATTR_INIT, OP_MATTR_PI, OP_MUTEX_INIT, OP_MATTR_DESTROY);
}

static void t_mutex_init_falls_back_silently_and_reports_it(ctest_t *t) {
    static const int errs[] = {EPERM, ENOSYS, ENOTSUP, EINVAL, EIO, ENOMEM};
    for (size_t i = 0; i < OSAL_ARR_LEN(errs); i++) {
        ports_mutex_t m;
        bool inh = true;
        osal_setup(t);
        osal_fake.err[OP_MATTR_PI] = errs[i];
        CHECK_EQ_I64(t, OSAL_CALL(mutex_init, &m, true, &inh), PORTS_OS_OK);
        OSAL_SEQ(t, OP_MATTR_INIT, OP_MATTR_PI, OP_MUTEX_INIT, OP_MATTR_DESTROY);
        CHECK(t, !inh && osal_fake.log[2].p1 == osal_fake.log[0].p0);
        CHECK(t, osal_fake.log[3].p0 == osal_fake.log[0].p0);
        osal_clear_log();
        CHECK_EQ_I64(t, OSAL_CALL(mutex_init, &m, true, NULL), PORTS_OS_OK);
    }
}

static void t_mutex_init_null_mutex_is_arg(ctest_t *t) {
    bool inh = true;
    osal_setup(t);
    CHECK_EQ_I64(t, OSAL_CALL(mutex_init, NULL, false, &inh), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, OSAL_CALL(mutex_init, NULL, true, &inh), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, OSAL_CALL(mutex_init, NULL, true, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, osal_fake.n, 0);
    CHECK(t, inh);
}

static void check_mutex_init_fault(ctest_t *t, bool want, bool sentinel, emap_t entry) {
    ports_mutex_t m;
    bool inh = sentinel;
    osal_setup(t);
    memset(&m, 0x5A, sizeof m);
    osal_fake.err[OP_MUTEX_INIT] = entry.e;
    CHECK_EQ_I64(t, OSAL_CALL(mutex_init, &m, want, &inh), entry.r);
    if (want) {
        OSAL_SEQ(t, OP_MATTR_INIT, OP_MATTR_PI, OP_MUTEX_INIT, OP_MATTR_DESTROY);
    } else {
        OSAL_SEQ(t, OP_MUTEX_INIT);
    }
    CHECK(t, osal_bytes_are(&m, sizeof m, 0x5A) && inh == sentinel);
}

static void check_mutex_attribute_fault(ctest_t *t, emap_t entry) {
    ports_mutex_t m;
    bool inh = true;
    osal_setup(t);
    memset(&m, 0x5A, sizeof m);
    osal_fake.err[OP_MATTR_INIT] = entry.e;
    CHECK_EQ_I64(t, OSAL_CALL(mutex_init, &m, true, &inh), entry.r);
    OSAL_SEQ(t, OP_MATTR_INIT);
    CHECK(t, osal_bytes_are(&m, sizeof m, 0x5A) && inh);
    osal_setup(t);
    inh = false;
    osal_fake.err[OP_MATTR_DESTROY] = entry.e;
    CHECK_EQ_I64(t, OSAL_CALL(mutex_init, &m, true, &inh), PORTS_OS_OK);
    OSAL_SEQ(t, OP_MATTR_INIT, OP_MATTR_PI, OP_MUTEX_INIT, OP_MATTR_DESTROY);
    CHECK(t, inh);
}

static void t_mutex_init_error_at_each_seam_call(ctest_t *t) {
    for (int mode = 0; mode < 4; mode++) {
        for (size_t i = 0; i < OSAL_ARR_LEN(osal_map_g); i++) {
            check_mutex_init_fault(t, (mode & 2) != 0, (mode & 1) != 0, osal_map_g[i]);
        }
    }
    for (size_t i = 0; i < OSAL_ARR_LEN(osal_map_g); i++) {
        check_mutex_attribute_fault(t, osal_map_g[i]);
    }
}

static void check_mutex_op_faults(ctest_t *t, ports_mutex_t *m) {
    for (size_t i = 0; i < OSAL_ARR_LEN(osal_map_g); i++) {
        emap_t entry = osal_map_g[i];
        osal_setup(t);
        osal_fake.err[OP_MUTEX_LOCK] = entry.e;
        CHECK_EQ_I64(t, OSAL_CALL(mutex_lock, m), entry.r);
        OSAL_SEQ(t, OP_MUTEX_LOCK);
        osal_setup(t);
        osal_fake.err[OP_MUTEX_UNLOCK] = entry.e;
        CHECK_EQ_I64(t, OSAL_CALL(mutex_unlock, m), entry.e == EPERM ? PORTS_OS_E_ARG : entry.r);
        OSAL_SEQ(t, OP_MUTEX_UNLOCK);
        osal_setup(t);
        osal_fake.err[OP_MUTEX_DESTROY] = entry.e;
        CHECK_EQ_I64(t, OSAL_CALL(mutex_destroy, m), entry.r);
        OSAL_SEQ(t, OP_MUTEX_DESTROY);
    }
}

static void t_mutex_lock_unlock_destroy_map_errors(ctest_t *t) {
    ports_mutex_t m;
    osal_setup(t);
    CHECK_EQ_I64(t, OSAL_CALL(mutex_lock, &m), PORTS_OS_OK);
    OSAL_SEQ(t, OP_MUTEX_LOCK);
    CHECK(t, osal_fake.log[0].p0 == (uintptr_t)&m);
    osal_clear_log();
    CHECK_EQ_I64(t, OSAL_CALL(mutex_unlock, &m), PORTS_OS_OK);
    OSAL_SEQ(t, OP_MUTEX_UNLOCK);
    CHECK(t, osal_fake.log[0].p0 == (uintptr_t)&m);
    osal_clear_log();
    CHECK_EQ_I64(t, OSAL_CALL(mutex_destroy, &m), PORTS_OS_OK);
    OSAL_SEQ(t, OP_MUTEX_DESTROY);
    CHECK(t, osal_fake.log[0].p0 == (uintptr_t)&m);
    check_mutex_op_faults(t, &m);
    osal_setup(t);
    CHECK_EQ_I64(t, OSAL_CALL(mutex_lock, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, OSAL_CALL(mutex_unlock, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, OSAL_CALL(mutex_destroy, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, osal_fake.n, 0);
}

static void t_cond_init_sequence(ctest_t *t) {
    ports_cond_t c;
    osal_setup(t);
    CHECK_EQ_I64(t, OSAL_CALL(cond_init, &c), PORTS_OS_OK);
    OSAL_SEQ(t, OP_CATTR_INIT, OP_CATTR_CLOCK, OP_COND_INIT, OP_CATTR_DESTROY);
    CHECK(t, osal_fake.log[0].p0 != 0 && osal_fake.log[1].p0 == osal_fake.log[0].p0);
    CHECK(t, osal_fake.log[2].p0 == (uintptr_t)&c && osal_fake.log[2].p1 == osal_fake.log[0].p0);
    CHECK(t, osal_fake.log[3].p0 == osal_fake.log[0].p0);
}

static void check_cond_attribute_entry(ctest_t *t, emap_t entry) {
    ports_cond_t c;
    osal_setup(t);
    memset(&c, 0x5A, sizeof c);
    osal_fake.err[OP_CATTR_INIT] = entry.e;
    CHECK_EQ_I64(t, OSAL_CALL(cond_init, &c), entry.r);
    OSAL_SEQ(t, OP_CATTR_INIT);
    CHECK(t, osal_bytes_are(&c, sizeof c, 0x5A));
    osal_setup(t);
    osal_fake.err[OP_CATTR_CLOCK] = entry.e;
    CHECK_EQ_I64(t, OSAL_CALL(cond_init, &c), entry.r);
    OSAL_SEQ(t, OP_CATTR_INIT, OP_CATTR_CLOCK, OP_CATTR_DESTROY);
    CHECK(t, osal_bytes_are(&c, sizeof c, 0x5A));
}

static void check_cond_init_entry(ctest_t *t, emap_t entry) {
    ports_cond_t c;
    osal_setup(t);
    memset(&c, 0x5A, sizeof c);
    osal_fake.err[OP_COND_INIT] = entry.e;
    CHECK_EQ_I64(t, OSAL_CALL(cond_init, &c), entry.r);
    OSAL_SEQ(t, OP_CATTR_INIT, OP_CATTR_CLOCK, OP_COND_INIT, OP_CATTR_DESTROY);
    CHECK(t, osal_bytes_are(&c, sizeof c, 0x5A));
    osal_setup(t);
    osal_fake.err[OP_CATTR_DESTROY] = entry.e;
    CHECK_EQ_I64(t, OSAL_CALL(cond_init, &c), PORTS_OS_OK);
    OSAL_SEQ(t, OP_CATTR_INIT, OP_CATTR_CLOCK, OP_COND_INIT, OP_CATTR_DESTROY);
}

static void t_cond_init_error_at_each_seam_call(ctest_t *t) {
    for (size_t i = 0; i < OSAL_ARR_LEN(osal_map_g); i++) {
        check_cond_attribute_entry(t, osal_map_g[i]);
        check_cond_init_entry(t, osal_map_g[i]);
    }
    osal_setup(t);
    CHECK_EQ_I64(t, OSAL_CALL(cond_init, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, osal_fake.n, 0);
}

static void check_cond_op_faults(ctest_t *t, ports_cond_t *c) {
    for (size_t i = 0; i < OSAL_ARR_LEN(osal_map_g); i++) {
        emap_t entry = osal_map_g[i];
        osal_setup(t);
        osal_fake.err[OP_COND_SIGNAL] = entry.e;
        CHECK_EQ_I64(t, OSAL_CALL(cond_signal, c), entry.r);
        OSAL_SEQ(t, OP_COND_SIGNAL);
        osal_setup(t);
        osal_fake.err[OP_COND_BROADCAST] = entry.e;
        CHECK_EQ_I64(t, OSAL_CALL(cond_broadcast, c), entry.r);
        OSAL_SEQ(t, OP_COND_BROADCAST);
        osal_setup(t);
        osal_fake.err[OP_COND_DESTROY] = entry.e;
        CHECK_EQ_I64(t, OSAL_CALL(cond_destroy, c), entry.r);
        OSAL_SEQ(t, OP_COND_DESTROY);
    }
}

static void t_cond_signal_broadcast_destroy(ctest_t *t) {
    ports_cond_t c;
    osal_setup(t);
    CHECK_EQ_I64(t, OSAL_CALL(cond_signal, &c), PORTS_OS_OK);
    OSAL_SEQ(t, OP_COND_SIGNAL);
    CHECK(t, osal_fake.log[0].p0 == (uintptr_t)&c);
    osal_clear_log();
    CHECK_EQ_I64(t, OSAL_CALL(cond_broadcast, &c), PORTS_OS_OK);
    OSAL_SEQ(t, OP_COND_BROADCAST);
    CHECK(t, osal_fake.log[0].p0 == (uintptr_t)&c);
    osal_clear_log();
    CHECK_EQ_I64(t, OSAL_CALL(cond_destroy, &c), PORTS_OS_OK);
    OSAL_SEQ(t, OP_COND_DESTROY);
    CHECK(t, osal_fake.log[0].p0 == (uintptr_t)&c);
    check_cond_op_faults(t, &c);
    osal_setup(t);
    CHECK_EQ_I64(t, OSAL_CALL(cond_signal, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, OSAL_CALL(cond_broadcast, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, OSAL_CALL(cond_destroy, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, osal_fake.n, 0);
}

static void t_cond_wait_until_converts_the_deadline_exactly(ctest_t *t) {
    static const struct {
        uint64_t ms;
        int64_t sec, nsec;
    } v[] = {
        {1, 0, 1000000},           {999, 0, 999000000},       {1000, 1, 0},
        {1001, 1, 1000000},        {1500, 1, 500000000},      {86400000, 86400, 0},
        {1234567, 1234, 567000000}, {1700000000123u, 1700000000, 123000000},
        {UINT64_MAX, 18446744073709551, 615000000},
    };
    ports_cond_t c;
    ports_mutex_t m;
    for (size_t i = 0; i < OSAL_ARR_LEN(v); i++) {
        osal_setup(t);
        CHECK_EQ_I64(t, OSAL_CALL(cond_wait_until, &c, &m, v[i].ms), PORTS_OS_OK);
        OSAL_SEQ(t, OP_COND_TIMEDWAIT);
        CHECK(t, osal_fake.log[0].p0 == (uintptr_t)&c && osal_fake.log[0].p1 == (uintptr_t)&m);
        CHECK_EQ_I64(t, osal_fake.log[0].a, v[i].sec);
        CHECK_EQ_I64(t, osal_fake.log[0].b, v[i].nsec);
    }
}

static void t_cond_wait_until_no_deadline_waits_untimed(ctest_t *t) {
    ports_cond_t c;
    ports_mutex_t m;
    osal_setup(t);
    CHECK_EQ_I64(t, OSAL_CALL(cond_wait_until, &c, &m, PORTS_NO_DEADLINE), PORTS_OS_OK);
    OSAL_SEQ(t, OP_COND_WAIT);
    CHECK(t, osal_fake.log[0].p0 == (uintptr_t)&c && osal_fake.log[0].p1 == (uintptr_t)&m);
    static const emap_t r[] = {{EINTR, PORTS_OS_OK}, {EINVAL, PORTS_OS_E_ARG}, {EPERM, PORTS_OS_E_PERM},
                               {EIO, PORTS_OS_E_FAIL}, {EAGAIN, PORTS_OS_E_RESOURCE}};
    for (size_t i = 0; i < OSAL_ARR_LEN(r); i++) {
        osal_setup(t);
        osal_fake.err[OP_COND_WAIT] = r[i].e;
        CHECK_EQ_I64(t, OSAL_CALL(cond_wait_until, &c, &m, PORTS_NO_DEADLINE), r[i].r);
        OSAL_SEQ(t, OP_COND_WAIT);
    }
}

static void t_cond_wait_until_maps_results(ctest_t *t) {
    static const emap_t r[] = {{0, PORTS_OS_OK},           {EINTR, PORTS_OS_OK},       {ETIMEDOUT, PORTS_OS_E_TIMEOUT},
                               {EINVAL, PORTS_OS_E_ARG},   {EPERM, PORTS_OS_E_PERM},   {EIO, PORTS_OS_E_FAIL},
                               {EAGAIN, PORTS_OS_E_RESOURCE}, {ENOMEM, PORTS_OS_E_RESOURCE}};
    ports_cond_t c;
    ports_mutex_t m;
    for (size_t i = 0; i < OSAL_ARR_LEN(r); i++) {
        osal_setup(t);
        osal_fake.err[OP_COND_TIMEDWAIT] = r[i].e;
        CHECK_EQ_I64(t, OSAL_CALL(cond_wait_until, &c, &m, 5000), r[i].r);
        OSAL_SEQ(t, OP_COND_TIMEDWAIT);
    }
    osal_setup(t);
    osal_fake.err[OP_COND_TIMEDWAIT] = ETIMEDOUT;
    CHECK_EQ_I64(t, OSAL_CALL(cond_wait_until, &c, &m, 1), PORTS_OS_E_TIMEOUT);
    OSAL_SEQ(t, OP_COND_TIMEDWAIT);
    CHECK_EQ_I64(t, osal_fake.log[0].a, 0);
    CHECK_EQ_I64(t, osal_fake.log[0].b, 1000000);
}

static void t_cond_wait_until_null_arguments_are_arg(ctest_t *t) {
    ports_cond_t c;
    ports_mutex_t m;
    osal_setup(t);
    CHECK_EQ_I64(t, OSAL_CALL(cond_wait_until, NULL, &m, 5000), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, OSAL_CALL(cond_wait_until, &c, NULL, 5000), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, OSAL_CALL(cond_wait_until, NULL, NULL, 5000), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, OSAL_CALL(cond_wait_until, NULL, &m, PORTS_NO_DEADLINE), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, OSAL_CALL(cond_wait_until, &c, NULL, PORTS_NO_DEADLINE), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, osal_fake.n, 0);
}

CTEST_SUITE("osal_sync",
    {"mutex_init_without_inheritance_is_one_seam_call", t_mutex_init_without_inheritance_is_one_seam_call},
    {"mutex_init_with_inheritance_sequence", t_mutex_init_with_inheritance_sequence},
    {"mutex_init_falls_back_silently_and_reports_it", t_mutex_init_falls_back_silently_and_reports_it},
    {"mutex_init_null_mutex_is_arg", t_mutex_init_null_mutex_is_arg},
    {"mutex_init_error_at_each_seam_call", t_mutex_init_error_at_each_seam_call},
    {"mutex_lock_unlock_destroy_map_errors", t_mutex_lock_unlock_destroy_map_errors},
    {"cond_init_sequence", t_cond_init_sequence},
    {"cond_init_error_at_each_seam_call", t_cond_init_error_at_each_seam_call},
    {"cond_signal_broadcast_destroy", t_cond_signal_broadcast_destroy},
    {"cond_wait_until_converts_the_deadline_exactly", t_cond_wait_until_converts_the_deadline_exactly},
    {"cond_wait_until_no_deadline_waits_untimed", t_cond_wait_until_no_deadline_waits_untimed},
    {"cond_wait_until_maps_results", t_cond_wait_until_maps_results},
    {"cond_wait_until_null_arguments_are_arg", t_cond_wait_until_null_arguments_are_arg})
