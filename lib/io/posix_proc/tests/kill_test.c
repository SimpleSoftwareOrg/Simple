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
    static char *const words[] = {"sleep", "60", NULL};
    static char *const environment[] = {"SIMPLE_PROC_TEST=1", NULL};
    pproc_start_t spec = {"/bin/sleep", words, environment, 3, {0u, 0u, 0u}};
    CHECK_EQ_I64(test, pproc_start(proc, &spec), PPROC_OK);
    CHECK_EQ_I64(test, pproc_start_poll(proc), PPROC_OK);
    pproc_kit_state()->event_count = 0;
}

static void check_waitid_options(ctest_t *test, size_t index, int id_type, int identifier) {
    kit_state_t *state = pproc_kit_state();
    CHECK_EQ_I64(test, state->events[index].kind, K_WAITID);
    CHECK_EQ_I64(test, state->events[index].first, id_type);
    CHECK_EQ_I64(test, state->events[index].second, identifier);
    CHECK_EQ_I64(test, state->events[index].third, WEXITED | WNOHANG | WNOWAIT);
}

static void check_kill_event(ctest_t *test, size_t index, int signal_number) {
    kit_state_t *state = pproc_kit_state();
    CHECK_EQ_I64(test, state->events[index].kind, K_KILL);
    CHECK_EQ_I64(test, state->events[index].first, -K_CHILD_PID);
    CHECK_EQ_I64(test, state->events[index].second, signal_number);
}

static void t_kill_sends_term_then_kill_after_grace(ctest_t *test) {
    pproc_t proc;
    kit_running(test, &proc, true);
    set_one(K_WAITID, 0);
    CHECK_EQ_I64(test, pproc_kill_step(&proc, 1000u, 100u), PPROC_OK);
    CHECK_EQ_U64(test, pproc_kit_state()->event_count, 2);
    check_waitid_options(test, 0, P_PIDFD, K_PIDFD);
    check_kill_event(test, 1, SIGTERM);
    pproc_kit_state()->event_count = 0;
    CHECK_EQ_I64(test, pproc_kill_step(&proc, 999u, 100u), PPROC_OK);
    CHECK_EQ_I64(test, pproc_kill_step(&proc, 1099u, 100u), PPROC_OK);
    CHECK_EQ_U64(test, pproc_kit_state()->event_count, 0);
    CHECK_EQ_I64(test, pproc_kill_step(&proc, 1100u, 100u), PPROC_OK);
    CHECK_EQ_U64(test, pproc_kit_state()->event_count, 2);
    check_waitid_options(test, 0, P_PIDFD, K_PIDFD);
    check_kill_event(test, 1, SIGKILL);
    pproc_kit_state()->event_count = 0;
    CHECK_EQ_I64(test, pproc_kill_step(&proc, 5000u, 100u), PPROC_OK);
    CHECK_EQ_U64(test, pproc_kit_state()->event_count, 0);
}

static void t_kill_when_leader_exited_signals_before_reaping(ctest_t *test) {
    pproc_t proc;
    kit_running(test, &proc, true);
    set_one(K_WAITID, 1);
    set_one(K_WAIT4, K_CHILD_PID);
    pproc_kit_state()->wait_status = 5 << 8;
    int killed[] = {K_WAITID, K_KILL, K_WAIT4};
    CHECK_EQ_I64(test, pproc_kill_step(&proc, 0u, 100u), PPROC_OK);
    CHECK(test, pproc_kit_matches(killed, 3u));
    check_waitid_options(test, 0, P_PIDFD, K_PIDFD);
    check_kill_event(test, 1, SIGTERM);
    CHECK_EQ_I64(test, pproc_kit_state()->events[2].first, K_CHILD_PID);
    pproc_exit_t result;
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &result), PPROC_OK);
    CHECK_EQ_I64(test, result.status, 5);
    CHECK_EQ_U64(test, pproc_kit_state()->event_count, 3);
    CHECK_EQ_I64(test, pproc_kill_step(&proc, 500u, 100u), PPROC_OK);
    CHECK_EQ_U64(test, pproc_kit_state()->event_count, 3);
}

static void t_kill_grace_when_leader_exited_sends_kill_before_reaping(ctest_t *test) {
    pproc_t proc;
    kit_running(test, &proc, true);
    set_one(K_WAITID, 0);
    CHECK_EQ_I64(test, pproc_kill_step(&proc, 0u, 100u), PPROC_OK);
    set_one(K_WAITID, 1);
    set_one(K_WAIT4, K_CHILD_PID);
    pproc_kit_state()->wait_status = SIGKILL;
    pproc_kit_state()->event_count = 0;
    int events[] = {K_WAITID, K_KILL, K_WAIT4};
    CHECK_EQ_I64(test, pproc_kill_step(&proc, 100u, 100u), PPROC_OK);
    CHECK(test, pproc_kit_matches(events, 3u));
    check_kill_event(test, 1, SIGKILL);
    pproc_exit_t result;
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &result), PPROC_OK);
    CHECK_EQ_I64(test, result.status, 0);
    CHECK_EQ_I64(test, result.signal_number, SIGKILL);
    CHECK_EQ_I64(test, pproc_kill_step(&proc, 1000u, 100u), PPROC_OK);
    CHECK_EQ_U64(test, pproc_kit_state()->event_count, 3);
}

static void t_kill_without_pidfd_watches_by_pid(ctest_t *test) {
    pproc_t proc;
    kit_running(test, &proc, false);
    set_one(K_WAITID, 0);
    CHECK_EQ_I64(test, pproc_kill_step(&proc, 0u, 100u), PPROC_OK);
    CHECK_EQ_U64(test, pproc_kit_state()->event_count, 2);
    check_waitid_options(test, 0, P_PID, K_CHILD_PID);
    check_kill_event(test, 1, SIGTERM);
}

static void t_kill_waitid_failure_reports_errno_without_signal(ctest_t *test) {
    pproc_t proc;
    kit_running(test, &proc, true);
    set_one(K_WAITID, -EIO);
    CHECK_EQ_I64(test, pproc_kill_step(&proc, 0u, 100u), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&proc), EIO);
    CHECK_EQ_U64(test, pproc_kit_count(K_KILL), 0);
}

static void t_kill_signal_failure_keeps_phase(ctest_t *test) {
    pproc_t proc;
    kit_running(test, &proc, true);
    set_one(K_WAITID, 0);
    set_one(K_KILL, -EPERM);
    CHECK_EQ_I64(test, pproc_kill_step(&proc, 0u, 100u), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&proc), EPERM);
    CHECK_EQ_U64(test, pproc_kit_count(K_KILL), 1);
    pproc_kit_state()->event_count = 0;
    set_one(K_KILL, 0);
    CHECK_EQ_I64(test, pproc_kill_step(&proc, 1000u, 100u), PPROC_OK);
    CHECK_EQ_U64(test, pproc_kit_count(K_KILL), 1);
    CHECK_EQ_I64(test, pproc_kit_state()->events[1].second, SIGTERM);
}

static void t_kill_reap_failure_reports_errno(ctest_t *test) {
    pproc_t proc;
    kit_running(test, &proc, true);
    set_one(K_WAITID, 1);
    set_one(K_WAIT4, -EIO);
    set_one(K_KILL, 0);
    CHECK_EQ_I64(test, pproc_kill_step(&proc, 0u, 100u), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&proc), EIO);
    CHECK_EQ_U64(test, pproc_kit_count(K_KILL), 1);
    CHECK_EQ_U64(test, pproc_kit_count(K_WAIT4), 1);
}

static void t_kill_accepts_pending_start(ctest_t *test) {
    pproc_kit_reset();
    pproc_t proc;
    CHECK(test, pproc_init(&proc, &pproc_kit_sys, pproc_kit_token_ptr()));
    static char *const words[] = {"sleep", "60", NULL};
    static char *const environment[] = {"SIMPLE_PROC_TEST=1", NULL};
    pproc_start_t spec = {"/bin/sleep", words, environment, 3, {0u, 0u, 0u}};
    CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_OK);
    pproc_kit_state()->event_count = 0;
    set_one(K_WAITID, 0);
    CHECK_EQ_I64(test, pproc_kill_step(&proc, 0u, 100u), PPROC_OK);
    CHECK_EQ_U64(test, pproc_kit_state()->event_count, 2);
    check_waitid_options(test, 0, P_PIDFD, K_PIDFD);
    check_kill_event(test, 1, SIGTERM);
}

static void t_kill_esrch_on_group_signals_child(ctest_t *test) {
    pproc_t proc;
    kit_running(test, &proc, true);
    set_one(K_WAITID, 0);
    int64_t values[] = {-ESRCH, 0};
    pproc_kit_set(K_KILL, values, 2u);
    CHECK_EQ_I64(test, pproc_kill_step(&proc, 0u, 100u), PPROC_OK);
    CHECK_EQ_U64(test, pproc_kit_count(K_KILL), 2);
    kit_state_t *state = pproc_kit_state();
    size_t first = pproc_kit_nth(K_KILL, 0);
    size_t second = pproc_kit_nth(K_KILL, 1);
    CHECK_EQ_I64(test, state->events[first].first, -K_CHILD_PID);
    CHECK_EQ_I64(test, state->events[first].second, SIGTERM);
    CHECK_EQ_I64(test, state->events[second].first, K_CHILD_PID);
    CHECK_EQ_I64(test, state->events[second].second, SIGTERM);
}

static void t_kill_rejects_bad_states(ctest_t *test) {
    pproc_kit_reset();
    pproc_t proc;
    CHECK_EQ_I64(test, pproc_kill_step(NULL, 0u, 1u), PPROC_ARG);
    CHECK(test, pproc_init(&proc, &pproc_kit_sys, pproc_kit_token_ptr()));
    CHECK_EQ_I64(test, pproc_kill_step(&proc, 0u, 1u), PPROC_ARG);
    CHECK_EQ_U64(test, pproc_kit_state()->event_count, 0);
}

CTEST_SUITE("posix_proc_kill",
    {"kill_sends_term_then_kill_after_grace", t_kill_sends_term_then_kill_after_grace},
    {"kill_when_leader_exited_signals_before_reaping", t_kill_when_leader_exited_signals_before_reaping},
    {"kill_grace_when_leader_exited_sends_kill_before_reaping",
     t_kill_grace_when_leader_exited_sends_kill_before_reaping},
    {"kill_without_pidfd_watches_by_pid", t_kill_without_pidfd_watches_by_pid},
    {"kill_waitid_failure_reports_errno_without_signal", t_kill_waitid_failure_reports_errno_without_signal},
    {"kill_signal_failure_keeps_phase", t_kill_signal_failure_keeps_phase},
    {"kill_reap_failure_reports_errno", t_kill_reap_failure_reports_errno},
    {"kill_accepts_pending_start", t_kill_accepts_pending_start},
    {"kill_esrch_on_group_signals_child", t_kill_esrch_on_group_signals_child},
    {"kill_rejects_bad_states", t_kill_rejects_bad_states})
