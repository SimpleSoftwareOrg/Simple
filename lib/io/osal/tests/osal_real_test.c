#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <string.h>
#include <time.h>

#include "ctest/ctest.h"
#include "lib/base/ports/ports.h"
#include "lib/io/osal/osal.h"

#define ROUNDS 40
#define STACK_BYTES (256u * 1024u)

#define REQUIRE(t, c)                                                                                              \
    do {                                                                                                           \
        bool ok_ = (c);                                                                                            \
        CHECK(t, ok_);                                                                                             \
        if (!ok_) {                                                                                                \
            return;                                                                                                \
        }                                                                                                          \
    } while (0)

_Alignas(64) static unsigned char g_stack[2][STACK_BYTES];

typedef struct shared_t {
    const ports_osal_t *os;
    ports_mutex_t mu;
    ports_cond_t cv;
    int turn;
    int hits[2];
    int fail;
} shared_t;

static shared_t S;

static uint64_t mono_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    uint64_t ms = (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
    return ms == 0 ? 1 : ms;
}

static void side(void *arg) {
    int me = (int)(intptr_t)arg;
    const ports_osal_t *os = S.os;
    for (int i = 0; i < ROUNDS; i++) {
        if (os->ops->mutex_lock(os->ctx, &S.mu) != PORTS_OS_OK) {
            S.fail = 1;
            return;
        }
        while (S.turn != me && !S.fail) {
            if (os->ops->cond_wait_until(os->ctx, &S.cv, &S.mu, mono_ms() + 5000u) != PORTS_OS_OK) {
                S.fail = 1;
            }
        }
        if (!S.fail) {
            S.hits[me]++;
            S.turn = 1 - me;
        }
        (void)os->ops->cond_broadcast(os->ctx, &S.cv);
        (void)os->ops->mutex_unlock(os->ctx, &S.mu);
        if (S.fail) {
            return;
        }
    }
}

static void abort_first_thread(const ports_osal_t *os, ports_thread_t *th0) {
    (void)os->ops->mutex_lock(os->ctx, &S.mu);
    S.fail = 1;
    (void)os->ops->cond_broadcast(os->ctx, &S.cv);
    (void)os->ops->mutex_unlock(os->ctx, &S.mu);
    (void)os->ops->thread_join(os->ctx, th0);
}

static void check_timed_wait_and_cleanup(ctest_t *t, const ports_osal_t *os) {
    CHECK_EQ_I64(t, os->ops->mutex_lock(os->ctx, &S.mu), PORTS_OS_OK);
    uint64_t d = mono_ms() + 20u;
    CHECK_EQ_I64(t, os->ops->cond_wait_until(os->ctx, &S.cv, &S.mu, d), PORTS_OS_E_TIMEOUT);
    CHECK(t, mono_ms() >= d);
    CHECK_EQ_I64(t, os->ops->cond_wait_until(os->ctx, &S.cv, &S.mu, 1), PORTS_OS_E_TIMEOUT);
    CHECK_EQ_I64(t, os->ops->mutex_unlock(os->ctx, &S.mu), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->cond_signal(os->ctx, &S.cv), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->cond_broadcast(os->ctx, &S.cv), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->cond_destroy(os->ctx, &S.cv), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->mutex_destroy(os->ctx, &S.mu), PORTS_OS_OK);
}

static bool port_ready(const ports_osal_t *os) { return os != NULL && os->ops != NULL; }

static bool shared_ready(const ports_osal_t *os) {
    bool inh = false;
    memset(&S, 0, sizeof S);
    S.os = os;
    if (!port_ready(os) || os->ops->mutex_init(os->ctx, &S.mu, true, &inh) != PORTS_OS_OK) return false;
    return os->ops->cond_init(os->ctx, &S.cv) == PORTS_OS_OK;
}

static void check_both_ended(ctest_t *t, const ports_osal_t *os, ports_thread_t *th0, ports_thread_t *th1) {
    CHECK_EQ_I64(t, os->ops->thread_join(os->ctx, th0), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->thread_join(os->ctx, th1), PORTS_OS_OK);
    CHECK_EQ_I64(t, S.hits[0], ROUNDS);
    CHECK_EQ_I64(t, S.hits[1], ROUNDS);
    CHECK_EQ_I64(t, S.fail, 0);
    CHECK_EQ_I64(t, os->ops->thread_join(os->ctx, th0), PORTS_OS_E_ARG);
}

static void t_real_threads_ping_pong_and_timed_wait(ctest_t *t) {
    const ports_osal_t *os = osal_port();
    ports_thread_t th0, th1;
    REQUIRE(t, shared_ready(os));
    REQUIRE(t, os->ops->thread_start(os->ctx, &th0, (ports_stack_t){g_stack[0], STACK_BYTES}, (ports_thread_run_t){side, (void *)(intptr_t)0}) == PORTS_OS_OK);
    ports_os_err_t rc1 = os->ops->thread_start(os->ctx, &th1, (ports_stack_t){g_stack[1], STACK_BYTES}, (ports_thread_run_t){side, (void *)(intptr_t)1});
    CHECK_EQ_I64(t, rc1, PORTS_OS_OK);
    if (rc1 != PORTS_OS_OK) {
        abort_first_thread(os, &th0);
        return;
    }
    check_both_ended(t, os, &th0, &th1);
    check_timed_wait_and_cleanup(t, os);
}

static void quick(void *arg) { (*(int *)arg)++; }

static void check_thread_refusals(ctest_t *t, const ports_osal_t *os, ports_thread_t *th, int *ran) {
    ports_thread_t zero;
    memset(&zero, 0, sizeof zero);
    CHECK_EQ_I64(t, os->ops->thread_start(os->ctx, NULL, (ports_stack_t){g_stack[0], STACK_BYTES}, (ports_thread_run_t){quick, (void *)ran}), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, os->ops->thread_start(os->ctx, th, (ports_stack_t){g_stack[0], STACK_BYTES}, (ports_thread_run_t){NULL, NULL}), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, os->ops->thread_start(os->ctx, th, (ports_stack_t){NULL, STACK_BYTES}, (ports_thread_run_t){quick, (void *)ran}), PORTS_OS_E_STACK);
    CHECK_EQ_I64(t, os->ops->thread_start(os->ctx, th, (ports_stack_t){g_stack[0], 1024}, (ports_thread_run_t){quick, (void *)ran}), PORTS_OS_E_STACK);
    CHECK_EQ_I64(t, os->ops->thread_start(os->ctx, th, (ports_stack_t){g_stack[0], OSAL_STACK_MIN},
            (ports_thread_run_t){quick, (void *)ran}), PORTS_OS_E_STACK);
    CHECK_EQ_I64(t, os->ops->thread_join(os->ctx, &zero), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, os->ops->thread_join(os->ctx, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, *ran, 0);
}

static void t_real_thread_runs_fn_and_handle_rules(ctest_t *t) {
    const ports_osal_t *os = osal_port();
    ports_thread_t th;
    static int ran;
    ran = 0;
    REQUIRE(t, port_ready(os));
    check_thread_refusals(t, os, &th, &ran);
    REQUIRE(t, os->ops->thread_start(os->ctx, &th, (ports_stack_t){g_stack[0] + 5, STACK_BYTES - 16u},
            (ports_thread_run_t){quick, (void *)&ran}) == PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->thread_join(os->ctx, &th), PORTS_OS_OK);
    CHECK_EQ_I64(t, ran, 1);
    CHECK_EQ_I64(t, os->ops->thread_join(os->ctx, &th), PORTS_OS_E_ARG);
    REQUIRE(t, os->ops->thread_start(os->ctx, &th, (ports_stack_t){g_stack[1], STACK_BYTES}, (ports_thread_run_t){quick, (void *)&ran}) == PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->thread_join(os->ctx, &th), PORTS_OS_OK);
    CHECK_EQ_I64(t, ran, 2);
}

static void check_cond_lifecycle(ctest_t *t, const ports_osal_t *os, ports_mutex_t *m) {
    ports_cond_t c;
    REQUIRE(t, os->ops->cond_init(os->ctx, &c) == PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->cond_signal(os->ctx, &c), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->cond_broadcast(os->ctx, &c), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->cond_wait_until(os->ctx, NULL, m, 5), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, os->ops->cond_wait_until(os->ctx, &c, NULL, 5), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, os->ops->mutex_lock(os->ctx, m), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->cond_wait_until(os->ctx, &c, m, 1), PORTS_OS_E_TIMEOUT);
    CHECK_EQ_I64(t, os->ops->mutex_unlock(os->ctx, m), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->cond_destroy(os->ctx, &c), PORTS_OS_OK);
}

static bool mutexes_ready(const ports_osal_t *os, ports_mutex_t m[3]) {
    bool inh = false;
    if (os->ops->mutex_init(os->ctx, &m[0], false, &inh) != PORTS_OS_OK || inh) return false;
    if (os->ops->mutex_init(os->ctx, &m[1], true, NULL) != PORTS_OS_OK) return false;
    return os->ops->mutex_init(os->ctx, &m[2], true, &inh) == PORTS_OS_OK;
}

static void check_lock_and_unlock(ctest_t *t, const ports_osal_t *os, ports_mutex_t *m) {
    CHECK_EQ_I64(t, os->ops->mutex_lock(os->ctx, m), PORTS_OS_OK);
    CHECK_EQ_I64(t, os->ops->mutex_unlock(os->ctx, m), PORTS_OS_OK);
}

static void t_real_mutex_cond_lifecycle(ctest_t *t) {
    const ports_osal_t *os = osal_port();
    ports_mutex_t m[3];
    bool inh = false;
    REQUIRE(t, port_ready(os));
    CHECK_EQ_I64(t, os->ops->mutex_init(os->ctx, NULL, false, &inh), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, os->ops->cond_init(os->ctx, NULL), PORTS_OS_E_ARG);
    REQUIRE(t, mutexes_ready(os, m));
    check_lock_and_unlock(t, os, &m[0]);
    check_lock_and_unlock(t, os, &m[1]);
    check_cond_lifecycle(t, os, &m[0]);
    for (size_t index = 0; index < 3; index++) CHECK_EQ_I64(t, os->ops->mutex_destroy(os->ctx, &m[index]), PORTS_OS_OK);
}

static void check_prio_bounds(ctest_t *t, const ports_osal_t *os) {
    ports_os_prio_ask_t ask = {PORTS_OS_PRIO_QOS_UI, 0};
    CHECK_EQ_I64(t, os->ops->thread_nice(os->ctx, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, os->ops->thread_prio_apply(os->ctx, &ask), PORTS_OS_E_UNSUPPORTED);
    ask = (ports_os_prio_ask_t){PORTS_OS_PRIO_FIFO, 100};
    CHECK_EQ_I64(t, os->ops->thread_prio_apply(os->ctx, &ask), PORTS_OS_E_ARG);
    ask.value = 0;
    CHECK_EQ_I64(t, os->ops->thread_prio_apply(os->ctx, &ask), PORTS_OS_E_ARG);
    ask = (ports_os_prio_ask_t){PORTS_OS_PRIO_NICE, 20};
    CHECK_EQ_I64(t, os->ops->thread_prio_apply(os->ctx, &ask), PORTS_OS_E_ARG);
    ask.value = -21;
    CHECK_EQ_I64(t, os->ops->thread_prio_apply(os->ctx, &ask), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, os->ops->thread_prio_apply(os->ctx, NULL), PORTS_OS_E_ARG);
}

static void t_real_priority_asks_never_lower(ctest_t *t) {
    const ports_osal_t *os = osal_port();
    int32_t nice = 99;
    REQUIRE(t, port_ready(os));
    ports_os_err_t rc = os->ops->thread_nice(os->ctx, &nice);
    CHECK(t, rc == PORTS_OS_OK || rc == PORTS_OS_E_UNSUPPORTED);
    if (rc == PORTS_OS_OK) {
        ports_os_prio_ask_t ask = {PORTS_OS_PRIO_NICE, nice};
        CHECK(t, nice >= -20 && nice <= 19);
        CHECK_EQ_I64(t, os->ops->thread_prio_apply(os->ctx, &ask), PORTS_OS_OK);
        if (nice < 19) {
            int32_t again = 99;
            ask.value = nice + 1;
            CHECK_EQ_I64(t, os->ops->thread_prio_apply(os->ctx, &ask), PORTS_OS_E_PERM);
            CHECK_EQ_I64(t, os->ops->thread_nice(os->ctx, &again), PORTS_OS_OK);
            CHECK_EQ_I64(t, again, nice);
        }
    } else {
        CHECK_EQ_I64(t, nice, 99);
    }
    check_prio_bounds(t, os);
}

CTEST_SUITE("osal_real",
    {"real_threads_ping_pong_and_timed_wait", t_real_threads_ping_pong_and_timed_wait},
    {"real_thread_runs_fn_and_handle_rules", t_real_thread_runs_fn_and_handle_rules},
    {"real_mutex_cond_lifecycle", t_real_mutex_cond_lifecycle},
    {"real_priority_asks_never_lower", t_real_priority_asks_never_lower})
