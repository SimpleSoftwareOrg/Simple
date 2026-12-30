#define _POSIX_C_SOURCE 200809L
#include <signal.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/io/posix_signal/posix_signal.h"

static volatile sig_atomic_t caught;

static void count_signal(int32_t signal_number) {
    (void)signal_number;
    caught = caught + 1;
}

static void t_every_signal_reaches_the_handler(ctest_t *t) {
    caught = 0;
    CHECK(t, posix_signal_catch(SIGTERM, count_signal));
    for (int round = 1; round <= 3; round++) {
        CHECK_EQ_I64(t, raise(SIGTERM), 0);
        CHECK_EQ_I64(t, caught, round);
    }
}

static void t_a_caught_signal_does_not_restart_calls(ctest_t *t) {
    struct sigaction now;
    CHECK(t, posix_signal_catch(SIGINT, count_signal));
    CHECK_EQ_I64(t, sigaction(SIGINT, NULL, &now), 0);
    CHECK_EQ_I64(t, now.sa_flags & (SA_RESTART | (int)SA_RESETHAND), 0);
}

static void t_a_blocked_signal_is_let_through(ctest_t *t) {
    sigset_t one;
    CHECK(t, sigemptyset(&one) == 0 && sigaddset(&one, SIGTERM) == 0);
    CHECK_EQ_I64(t, sigprocmask(SIG_BLOCK, &one, NULL), 0);
    caught = 0;
    CHECK(t, posix_signal_catch(SIGTERM, count_signal));
    CHECK_EQ_I64(t, raise(SIGTERM), 0);
    CHECK_EQ_I64(t, caught, 1);
}

static void t_a_number_that_is_no_signal_is_refused(ctest_t *t) {
    CHECK(t, !posix_signal_catch(SIGKILL, count_signal));
    CHECK(t, !posix_signal_catch(-1, count_signal));
}

CTEST_SUITE("posix_signal", {"every_signal_reaches_the_handler", t_every_signal_reaches_the_handler},
            {"a_caught_signal_does_not_restart_calls", t_a_caught_signal_does_not_restart_calls},
            {"a_blocked_signal_is_let_through", t_a_blocked_signal_is_let_through},
            {"a_number_that_is_no_signal_is_refused", t_a_number_that_is_no_signal_is_refused})
