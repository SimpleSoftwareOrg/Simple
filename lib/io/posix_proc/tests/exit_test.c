#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <linux/wait.h>
#include <sys/wait.h>

#include "ctest/ctest.h"
#include "lib/io/posix_proc/posix_proc.h"
#include "lib/io/posix_proc/tests/kit.h"

static void set_one(int kind, int64_t value) { pproc_kit_set(kind, &value, 1u); }

static void kit_running(ctest_t *test, pproc_t *proc, bool use_pidfd) {
    pproc_kit_reset();
    if (!use_pidfd) {
        set_one(K_PIDFD_OPEN, -ENOSYS);
    }
    CHECK(test, pproc_init(proc, &pproc_kit_sys, pproc_kit_token_ptr()));
    static char *const words[] = {"echo", "hello", NULL};
    static char *const environment[] = {"SIMPLE_PROC_TEST=1", NULL};
    pproc_start_t spec = {"/bin/echo", words, environment, 3, {0u, 0u, 0u}};
    CHECK_EQ_I64(test, pproc_start(proc, &spec), PPROC_OK);
    CHECK_EQ_I64(test, pproc_start_poll(proc), PPROC_OK);
    pproc_kit_state()->event_count = 0;
}

static void t_exit_returns_again_while_running(ctest_t *test) {
    pproc_t proc;
    kit_running(test, &proc, true);
    set_one(K_WAITID, 0);
    pproc_exit_t result = {77, 77, 77u, 77u, 77u};
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &result), PPROC_AGAIN);
    CHECK_EQ_I64(test, result.status, 77);
    CHECK_EQ_I64(test, result.signal_number, 77);
    CHECK_EQ_U64(test, pproc_kit_count(K_WAITID), 1);
    CHECK_EQ_U64(test, pproc_kit_count(K_WAIT4), 0);
    kit_state_t *state = pproc_kit_state();
    CHECK_EQ_I64(test, state->events[0].first, P_PIDFD);
    CHECK_EQ_I64(test, state->events[0].second, K_PIDFD);
    CHECK_EQ_I64(test, state->events[0].third, WEXITED | WNOHANG | WNOWAIT);
}

static void check_poll_killed_group_and_reaped(ctest_t *test, kit_state_t *state) {
    CHECK_EQ_U64(test, pproc_kit_count(K_WAITID), 1);
    CHECK_EQ_U64(test, pproc_kit_count(K_WAIT4), 1);
    CHECK_EQ_U64(test, pproc_kit_count(K_KILL), 1);
    CHECK_EQ_I64(test, state->events[1].kind, K_KILL);
    CHECK_EQ_I64(test, state->events[1].first, -K_CHILD_PID);
    CHECK_EQ_I64(test, state->events[1].second, SIGKILL);
    CHECK_EQ_I64(test, state->events[2].kind, K_WAIT4);
    CHECK_EQ_I64(test, state->events[2].first, K_CHILD_PID);
    CHECK_EQ_I64(test, state->events[2].second, WNOHANG);
}

static void t_exit_pidfd_reaps_and_remembers_status_and_rusage(ctest_t *test) {
    pproc_t proc;
    kit_running(test, &proc, true);
    set_one(K_WAITID, 1);
    set_one(K_WAIT4, K_CHILD_PID);
    kit_state_t *state = pproc_kit_state();
    state->wait_status = 7 << 8;
    state->wait_user_us = 123u;
    state->wait_sys_us = 456u;
    state->wait_rss_bytes = 789u;
    pproc_exit_t result;
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &result), PPROC_OK);
    CHECK_EQ_I64(test, result.status, 7);
    CHECK_EQ_I64(test, result.signal_number, 0);
    CHECK_EQ_U64(test, result.user_time_us, 123);
    CHECK_EQ_U64(test, result.system_time_us, 456);
    CHECK_EQ_U64(test, result.max_rss_bytes, 789);
    check_poll_killed_group_and_reaped(test, state);
    pproc_exit_t again = {0};
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &again), PPROC_OK);
    CHECK_EQ_U64(test, again.max_rss_bytes, 789);
    CHECK_EQ_U64(test, state->event_count, 3);
}

static void t_exit_reports_death_signal(ctest_t *test) {
    pproc_t proc;
    kit_running(test, &proc, true);
    set_one(K_WAITID, 1);
    set_one(K_WAIT4, K_CHILD_PID);
    pproc_kit_state()->wait_status = SIGTERM;
    pproc_exit_t result;
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &result), PPROC_OK);
    CHECK_EQ_I64(test, result.status, 0);
    CHECK_EQ_I64(test, result.signal_number, SIGTERM);
}

static void t_exit_running_then_exiting_over_pidfd(ctest_t *test) {
    pproc_t proc;
    kit_running(test, &proc, true);
    int64_t values[] = {0, 1};
    pproc_kit_set(K_WAITID, values, 2u);
    set_one(K_WAIT4, K_CHILD_PID);
    pproc_kit_state()->wait_status = 4 << 8;
    pproc_exit_t result;
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &result), PPROC_AGAIN);
    CHECK_EQ_U64(test, pproc_kit_count(K_WAITID), 1);
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &result), PPROC_OK);
    CHECK_EQ_I64(test, result.status, 4);
    CHECK_EQ_U64(test, pproc_kit_count(K_WAITID), 2);
    CHECK_EQ_U64(test, pproc_kit_count(K_WAIT4), 1);
}

static void t_exit_fallback_without_pidfd_uses_wait4(ctest_t *test) {
    pproc_t proc;
    kit_running(test, &proc, false);
    int64_t observed[] = {0, 1};
    pproc_kit_set(K_WAITID, observed, 2u);
    set_one(K_WAIT4, K_CHILD_PID);
    pproc_kit_state()->wait_status = 3 << 8;
    pproc_exit_t result;
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &result), PPROC_AGAIN);
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &result), PPROC_OK);
    CHECK_EQ_I64(test, result.status, 3);
    CHECK_EQ_U64(test, pproc_kit_count(K_WAITID), 2);
    CHECK_EQ_U64(test, pproc_kit_count(K_WAIT4), 1);
    CHECK_EQ_U64(test, pproc_kit_count(K_KILL), 1);
    kit_state_t *state = pproc_kit_state();
    CHECK_EQ_I64(test, state->events[0].first, P_PID);
    CHECK_EQ_I64(test, state->events[0].second, K_CHILD_PID);
    CHECK_EQ_I64(test, state->events[0].third, WEXITED | WNOHANG | WNOWAIT);
    CHECK_EQ_I64(test, state->events[2].first, -K_CHILD_PID);
    CHECK_EQ_I64(test, state->events[2].second, SIGKILL);
    CHECK_EQ_I64(test, state->events[3].first, K_CHILD_PID);
    CHECK_EQ_I64(test, state->events[3].second, WNOHANG);
}

static void t_exit_interrupted_is_again_and_errors_set_errno(ctest_t *test) {
    pproc_t proc;
    kit_running(test, &proc, true);
    set_one(K_WAITID, -EINTR);
    pproc_exit_t result = {55, 55, 0u, 0u, 0u};
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &result), PPROC_AGAIN);
    CHECK_EQ_I64(test, result.status, 55);
    set_one(K_WAITID, -EIO);
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &result), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&proc), EIO);
    CHECK_EQ_I64(test, result.status, 55);
    kit_running(test, &proc, false);
    set_one(K_WAITID, -EINTR);
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &result), PPROC_AGAIN);
    set_one(K_WAITID, -EIO);
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &result), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&proc), EIO);
}

static void t_exit_wait4_failure_or_zero_after_waitid(ctest_t *test) {
    pproc_t proc;
    kit_running(test, &proc, true);
    set_one(K_WAITID, 1);
    set_one(K_WAIT4, -EIO);
    pproc_exit_t result;
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &result), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&proc), EIO);
    pproc_kit_state()->event_count = 0;
    int64_t zero_exit[] = {1, 1};
    int64_t zero_wait[] = {0, K_CHILD_PID};
    pproc_kit_set(K_WAITID, zero_exit, 2u);
    pproc_kit_set(K_WAIT4, zero_wait, 2u);
    pproc_kit_state()->wait_status = 9 << 8;
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &result), PPROC_AGAIN);
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &result), PPROC_OK);
    CHECK_EQ_I64(test, result.status, 9);
}

static void t_exit_and_close_reject_bad_states(ctest_t *test) {
    pproc_t proc;
    pproc_exit_t result;
    CHECK_EQ_I64(test, pproc_poll_exit(NULL, &result), PPROC_ARG);
    CHECK_EQ_I64(test, pproc_close(NULL), PPROC_ARG);
    pproc_kit_reset();
    CHECK(test, pproc_init(&proc, &pproc_kit_sys, pproc_kit_token_ptr()));
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &result), PPROC_ARG);
    CHECK_EQ_I64(test, pproc_close(&proc), PPROC_ARG);
    kit_running(test, &proc, true);
    CHECK_EQ_I64(test, pproc_close(&proc), PPROC_ARG);
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, NULL), PPROC_ARG);
    CHECK_EQ_U64(test, pproc_kit_state()->event_count, 0);
}

static void t_close_after_exit_closes_pipes_and_pidfd(ctest_t *test) {
    pproc_t proc;
    kit_running(test, &proc, true);
    set_one(K_WAITID, 1);
    set_one(K_WAIT4, K_CHILD_PID);
    pproc_exit_t result;
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &result), PPROC_OK);
    pproc_kit_state()->event_count = 0;
    CHECK_EQ_I64(test, pproc_close(&proc), PPROC_OK);
    int64_t closed[4] = {0};
    size_t count = pproc_kit_closed(closed, 4u);
    CHECK_EQ_U64(test, count, 3);
    CHECK_EQ_I64(test, closed[0], 10);
    CHECK_EQ_I64(test, closed[1], 12);
    CHECK_EQ_I64(test, closed[2], K_PIDFD);
    CHECK_EQ_I64(test, pproc_pid(&proc), -1);
    CHECK_EQ_I64(test, pproc_close(&proc), PPROC_ARG);
    CHECK_EQ_U64(test, pproc_kit_state()->event_count, 3);
}

static void t_close_without_pidfd_closes_only_two_pipes(ctest_t *test) {
    pproc_t proc;
    kit_running(test, &proc, false);
    set_one(K_WAITID, 1);
    set_one(K_WAIT4, K_CHILD_PID);
    pproc_exit_t result;
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &result), PPROC_OK);
    pproc_kit_state()->event_count = 0;
    CHECK_EQ_I64(test, pproc_close(&proc), PPROC_OK);
    int64_t closed[4] = {0};
    size_t count = pproc_kit_closed(closed, 4u);
    CHECK_EQ_U64(test, count, 2);
    CHECK_EQ_I64(test, closed[0], 10);
    CHECK_EQ_I64(test, closed[1], 12);
}

static void t_exit_ignores_esrch_when_killing_group(ctest_t *test) {
    pproc_t proc;
    kit_running(test, &proc, true);
    set_one(K_WAITID, 1);
    set_one(K_KILL, -ESRCH);
    set_one(K_WAIT4, K_CHILD_PID);
    pproc_kit_state()->wait_status = 6 << 8;
    pproc_exit_t result;
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &result), PPROC_OK);
    CHECK_EQ_I64(test, result.status, 6);
    CHECK_EQ_U64(test, pproc_kit_count(K_KILL), 1);
    CHECK_EQ_U64(test, pproc_kit_count(K_WAIT4), 1);
}

static void t_close_after_exit_with_pending_start_closes_error_pipe(ctest_t *test) {
    pproc_kit_reset();
    pproc_t proc;
    CHECK(test, pproc_init(&proc, &pproc_kit_sys, pproc_kit_token_ptr()));
    static char *const words[] = {"echo", "hello", NULL};
    static char *const environment[] = {"SIMPLE_PROC_TEST=1", NULL};
    pproc_start_t spec = {"/bin/echo", words, environment, 3, {0u, 0u, 0u}};
    CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_OK);
    pproc_kit_state()->event_count = 0;
    set_one(K_WAITID, 1);
    set_one(K_WAIT4, K_CHILD_PID);
    pproc_kit_state()->wait_status = 2 << 8;
    pproc_exit_t result;
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &result), PPROC_OK);
    CHECK_EQ_I64(test, result.status, 2);
    CHECK_EQ_U64(test, pproc_kit_count(K_KILL), 1);
    pproc_kit_state()->event_count = 0;
    CHECK_EQ_I64(test, pproc_close(&proc), PPROC_OK);
    int64_t closed[4] = {0};
    size_t count = pproc_kit_closed(closed, 4u);
    CHECK_EQ_U64(test, count, 4);
    CHECK_EQ_I64(test, closed[0], 10);
    CHECK_EQ_I64(test, closed[1], 12);
    CHECK_EQ_I64(test, closed[2], 14);
    CHECK_EQ_I64(test, closed[3], K_PIDFD);
}

CTEST_SUITE("posix_proc_exit",
    {"exit_returns_again_while_running", t_exit_returns_again_while_running},
    {"exit_pidfd_reaps_and_remembers_status_and_rusage", t_exit_pidfd_reaps_and_remembers_status_and_rusage},
    {"exit_reports_death_signal", t_exit_reports_death_signal},
    {"exit_running_then_exiting_over_pidfd", t_exit_running_then_exiting_over_pidfd},
    {"exit_fallback_without_pidfd_uses_wait4", t_exit_fallback_without_pidfd_uses_wait4},
    {"exit_interrupted_is_again_and_errors_set_errno", t_exit_interrupted_is_again_and_errors_set_errno},
    {"exit_wait4_failure_or_zero_after_waitid", t_exit_wait4_failure_or_zero_after_waitid},
    {"exit_ignores_esrch_when_killing_group", t_exit_ignores_esrch_when_killing_group},
    {"exit_and_close_reject_bad_states", t_exit_and_close_reject_bad_states},
    {"close_after_exit_closes_pipes_and_pidfd", t_close_after_exit_closes_pipes_and_pidfd},
    {"close_without_pidfd_closes_only_two_pipes", t_close_without_pidfd_closes_only_two_pipes},
    {"close_after_exit_with_pending_start_closes_error_pipe",
     t_close_after_exit_with_pending_start_closes_error_pipe})
