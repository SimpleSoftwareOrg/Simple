#include <asm/fcntl.h>
#include <errno.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_proc/posix_proc.h"
#include "lib/io/posix_proc/tests/kit.h"

static const size_t MEMBER_OFFSETS[] = {
    offsetof(pproc_sys_t, getpid), offsetof(pproc_sys_t, getppid), offsetof(pproc_sys_t, pipe2),
    offsetof(pproc_sys_t, fork), offsetof(pproc_sys_t, execve), offsetof(pproc_sys_t, exit),
    offsetof(pproc_sys_t, close), offsetof(pproc_sys_t, close_range), offsetof(pproc_sys_t, getrlimit),
    offsetof(pproc_sys_t, setrlimit), offsetof(pproc_sys_t, fcntl), offsetof(pproc_sys_t, read),
    offsetof(pproc_sys_t, write), offsetof(pproc_sys_t, open), offsetof(pproc_sys_t, dup2),
    offsetof(pproc_sys_t, fchdir), offsetof(pproc_sys_t, setpgid), offsetof(pproc_sys_t, prctl),
    offsetof(pproc_sys_t, sigprocmask_reset), offsetof(pproc_sys_t, sigaction_default),
    offsetof(pproc_sys_t, kill), offsetof(pproc_sys_t, wait4), offsetof(pproc_sys_t, waitid),
    offsetof(pproc_sys_t, pidfd_open)
};

static void spec_simple(pproc_start_t *spec) {
    static char *const words[] = {"echo", "hello", NULL};
    static char *const environment[] = {"SIMPLE_PROC_TEST=1", NULL};
    *spec = (pproc_start_t){"/bin/echo", words, environment, 3, {0u, 0u, 0u}};
}

static void kit_start(ctest_t *test, pproc_t *proc) {
    pproc_kit_reset();
    CHECK(test, pproc_init(proc, &pproc_kit_sys, pproc_kit_token_ptr()));
}

static void kit_pending(ctest_t *test, pproc_t *proc) {
    kit_start(test, proc);
    pproc_start_t spec;
    spec_simple(&spec);
    CHECK_EQ_I64(test, pproc_start(proc, &spec), PPROC_OK);
}

static void kit_running(ctest_t *test, pproc_t *proc) {
    kit_pending(test, proc);
    CHECK_EQ_I64(test, pproc_start_poll(proc), PPROC_OK);
    pproc_kit_state()->event_count = 0;
}

static void set_one(int kind, int64_t value) { pproc_kit_set(kind, &value, 1u); }

static void t_init_rejects_each_missing_seam_entry(ctest_t *test) {
    pproc_kit_reset();
    pproc_t proc;
    memset(&proc, 0xA5, sizeof proc);
    pproc_t saved = proc;
    CHECK(test, !pproc_init(NULL, &pproc_kit_sys, pproc_kit_token_ptr()));
    CHECK(test, !pproc_init(&proc, NULL, pproc_kit_token_ptr()));
    for (size_t index = 0; index < sizeof MEMBER_OFFSETS / sizeof MEMBER_OFFSETS[0]; index++) {
        pproc_sys_t broken = pproc_kit_sys;
        memset((char *)&broken + MEMBER_OFFSETS[index], 0, sizeof broken.getpid);
        CHECK(test, !pproc_init(&proc, &broken, pproc_kit_token_ptr()));
        CHECK_EQ_MEM(test, &proc, sizeof proc, &saved, sizeof saved);
    }
}

static void t_init_real_and_accessors(ctest_t *test) {
    pproc_t proc;
    CHECK_EQ_I64(test, pproc_pid(NULL), -1);
    CHECK_EQ_I64(test, pproc_error(NULL), 0);
    CHECK(test, !pproc_init_real(NULL));
    CHECK(test, pproc_init_real(&proc));
    CHECK_EQ_I64(test, pproc_pid(&proc), -1);
    CHECK_EQ_I64(test, pproc_error(&proc), 0);
}

static void t_start_rejects_bad_arguments_without_a_call(ctest_t *test) {
    pproc_t proc;
    kit_start(test, &proc);
    pproc_start_t spec;
    spec_simple(&spec);
    CHECK_EQ_I64(test, pproc_start(NULL, &spec), PPROC_ARG);
    CHECK_EQ_I64(test, pproc_start(&proc, NULL), PPROC_ARG);
    spec.program = "relative/program";
    CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_ARG);
    spec_simple(&spec);
    spec.argv = NULL;
    CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_ARG);
    spec_simple(&spec);
    spec.environment = NULL;
    CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_ARG);
    spec_simple(&spec);
    spec.cwd_fd = -1;
    CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_ARG);
    CHECK_EQ_U64(test, pproc_kit_state()->event_count, 0);
}

static void t_start_opens_pipes_forks_and_sets_parent_state(ctest_t *test) {
    pproc_t proc;
    kit_start(test, &proc);
    pproc_start_t spec;
    spec_simple(&spec);
    CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_OK);
    static const int KINDS[] = {K_GETPID, K_PIPE2, K_PIPE2, K_PIPE2, K_FORK, K_CLOSE, K_CLOSE, K_CLOSE,
                                K_SETPGID, K_FCNTL, K_FCNTL, K_FCNTL, K_PIDFD_OPEN};
    CHECK(test, pproc_kit_matches(KINDS, sizeof KINDS / sizeof KINDS[0]));
    kit_state_t *state = pproc_kit_state();
    CHECK_EQ_I64(test, state->events[1].third, O_CLOEXEC);
    CHECK_EQ_I64(test, state->events[2].third, O_CLOEXEC);
    CHECK_EQ_I64(test, state->events[3].third, O_CLOEXEC);
    CHECK_EQ_I64(test, state->events[5].first, 11);
    CHECK_EQ_I64(test, state->events[6].first, 13);
    CHECK_EQ_I64(test, state->events[7].first, 15);
    CHECK_EQ_I64(test, state->events[8].first, K_CHILD_PID);
    CHECK_EQ_I64(test, state->events[8].second, K_CHILD_PID);
    CHECK_EQ_I64(test, state->events[9].first, 10);
    CHECK_EQ_I64(test, state->events[9].third, O_NONBLOCK);
    CHECK_EQ_I64(test, state->events[10].first, 12);
    CHECK_EQ_I64(test, state->events[10].third, O_NONBLOCK);
    CHECK_EQ_I64(test, state->events[11].first, 14);
    CHECK_EQ_I64(test, state->events[11].third, O_NONBLOCK);
    CHECK_EQ_I64(test, state->events[12].first, K_CHILD_PID);
    CHECK_EQ_I64(test, pproc_pid(&proc), K_CHILD_PID);
    CHECK_EQ_I64(test, proc.error_fd, 14);
    CHECK_EQ_I64(test, state->bad_context, 0);
}

static void t_start_poll_end_of_file_completes_start(ctest_t *test) {
    pproc_t proc;
    kit_pending(test, &proc);
    set_one(K_READ, 0);
    CHECK_EQ_I64(test, pproc_start_poll(&proc), PPROC_OK);
    kit_state_t *state = pproc_kit_state();
    CHECK_EQ_U64(test, pproc_kit_count(K_READ), 1);
    size_t read_index = pproc_kit_nth(K_READ, 0);
    CHECK_EQ_I64(test, state->events[read_index].first, 14);
    CHECK_EQ_I64(test, state->events[read_index + 1u].kind, K_CLOSE);
    CHECK_EQ_I64(test, state->events[read_index + 1u].first, 14);
    CHECK_EQ_I64(test, proc.error_fd, -1);
    CHECK_EQ_I64(test, pproc_pid(&proc), K_CHILD_PID);
    CHECK_EQ_U64(test, pproc_kit_count(K_KILL), 0);
    CHECK_EQ_U64(test, pproc_kit_count(K_CLOSE), 4);
    size_t events = state->event_count;
    CHECK_EQ_I64(test, pproc_start_poll(&proc), PPROC_ARG);
    CHECK_EQ_U64(test, state->event_count, events);
}

static void t_start_poll_would_block_and_interrupt_stay_pending(ctest_t *test) {
    const int errors[] = {EAGAIN, EINTR};
    for (size_t index = 0; index < sizeof errors / sizeof errors[0]; index++) {
        pproc_t proc;
        kit_pending(test, &proc);
        set_one(K_READ, -errors[index]);
        CHECK_EQ_I64(test, pproc_start_poll(&proc), PPROC_AGAIN);
        CHECK_EQ_I64(test, proc.error_fd, 14);
        CHECK_EQ_I64(test, pproc_pid(&proc), K_CHILD_PID);
        CHECK_EQ_U64(test, pproc_kit_count(K_KILL), 0);
        CHECK_EQ_U64(test, pproc_kit_count(K_CLOSE), 3);
        set_one(K_READ, 0);
        CHECK_EQ_I64(test, pproc_start_poll(&proc), PPROC_OK);
        CHECK_EQ_I64(test, proc.error_fd, -1);
        CHECK_EQ_U64(test, pproc_kit_count(K_KILL), 0);
        CHECK_EQ_U64(test, pproc_kit_count(K_CLOSE), 4);
    }
}

static void t_start_poll_rejects_bad_state(ctest_t *test) {
    CHECK_EQ_I64(test, pproc_start_poll(NULL), PPROC_ARG);
    pproc_t proc;
    kit_start(test, &proc);
    CHECK_EQ_I64(test, pproc_start_poll(&proc), PPROC_ARG);
    CHECK_EQ_U64(test, pproc_kit_state()->event_count, 0);
}

static void t_start_rejects_a_second_start_while_active(ctest_t *test) {
    pproc_t proc;
    kit_running(test, &proc);
    pproc_start_t spec;
    spec_simple(&spec);
    CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_ARG);
    CHECK_EQ_U64(test, pproc_kit_state()->event_count, 0);
}

static void t_start_getpid_failure_leaves_no_pipe(ctest_t *test) {
    pproc_t proc;
    kit_start(test, &proc);
    set_one(K_GETPID, -EIO);
    pproc_start_t spec;
    spec_simple(&spec);
    CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&proc), EIO);
    CHECK_EQ_I64(test, pproc_pid(&proc), -1);
    CHECK_EQ_U64(test, pproc_kit_count(K_PIPE2), 0);
}

static void t_start_pipe_failure_closes_only_opened_pipes(ctest_t *test) {
    for (size_t failing = 0; failing < 3; failing++) {
        pproc_t proc;
        kit_start(test, &proc);
        int64_t values[3] = {0, 0, 0};
        values[failing] = -ENOMEM;
        pproc_kit_set(K_PIPE2, values, failing + 1u);
        pproc_start_t spec;
        spec_simple(&spec);
        CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_ERR);
        CHECK_EQ_I64(test, pproc_error(&proc), ENOMEM);
        CHECK_EQ_I64(test, pproc_pid(&proc), -1);
        CHECK_EQ_U64(test, pproc_kit_count(K_CLOSE), failing * 2u);
        CHECK_EQ_U64(test, pproc_kit_count(K_FORK), 0);
    }
}

static void t_start_fork_failure_closes_every_pipe(ctest_t *test) {
    pproc_t proc;
    kit_start(test, &proc);
    set_one(K_FORK, -EAGAIN);
    pproc_start_t spec;
    spec_simple(&spec);
    CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&proc), EAGAIN);
    CHECK_EQ_I64(test, pproc_pid(&proc), -1);
    int64_t closed[8] = {0};
    size_t count = pproc_kit_closed(closed, 8u);
    CHECK_EQ_U64(test, count, 6);
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_I64(test, closed[index], (int64_t)(10 + index));
    }
}

static void check_parent_cleanup(ctest_t *test, pproc_t *proc, int error_number, size_t close_count) {
    CHECK_EQ_I64(test, pproc_error(proc), error_number);
    CHECK_EQ_I64(test, pproc_pid(proc), -1);
    CHECK_EQ_U64(test, pproc_kit_count(K_KILL), 1);
    size_t kill_index = pproc_kit_nth(K_KILL, 0);
    CHECK_EQ_I64(test, pproc_kit_state()->events[kill_index].first, K_CHILD_PID);
    CHECK_EQ_I64(test, pproc_kit_state()->events[kill_index].second, SIGKILL);
    CHECK_EQ_U64(test, pproc_kit_count(K_WAIT4), 1);
    CHECK_EQ_U64(test, pproc_kit_count(K_CLOSE), close_count);
}

static void check_poll_cleanup(ctest_t *test, pproc_t *proc, int error_number, size_t close_count) {
    CHECK_EQ_I64(test, pproc_error(proc), error_number);
    CHECK_EQ_I64(test, pproc_pid(proc), -1);
    CHECK_EQ_I64(test, proc->error_fd, -1);
    CHECK_EQ_U64(test, pproc_kit_count(K_KILL), 2);
    size_t first_kill = pproc_kit_nth(K_KILL, 0);
    size_t second_kill = pproc_kit_nth(K_KILL, 1);
    kit_state_t *state = pproc_kit_state();
    CHECK_EQ_I64(test, state->events[first_kill].first, -K_CHILD_PID);
    CHECK_EQ_I64(test, state->events[first_kill].second, SIGKILL);
    CHECK_EQ_I64(test, state->events[second_kill].first, K_CHILD_PID);
    CHECK_EQ_I64(test, state->events[second_kill].second, SIGKILL);
    CHECK_EQ_U64(test, pproc_kit_count(K_WAIT4), 1);
    CHECK_EQ_U64(test, pproc_kit_count(K_CLOSE), close_count);
}

static void t_start_setpgid_failure_cleans_up(ctest_t *test) {
    pproc_t proc;
    kit_start(test, &proc);
    set_one(K_SETPGID, -EPERM);
    pproc_start_t spec;
    spec_simple(&spec);
    CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_ERR);
    check_parent_cleanup(test, &proc, EPERM, 6u);
}

static void t_start_setpgid_access_denied_starts_without_kill(ctest_t *test) {
    pproc_t proc;
    kit_start(test, &proc);
    set_one(K_SETPGID, -EACCES);
    pproc_start_t spec;
    spec_simple(&spec);
    CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_OK);
    CHECK_EQ_U64(test, pproc_kit_count(K_KILL), 0);
    CHECK_EQ_I64(test, pproc_start_poll(&proc), PPROC_OK);
    CHECK_EQ_U64(test, pproc_kit_count(K_KILL), 0);
    CHECK_EQ_I64(test, pproc_pid(&proc), K_CHILD_PID);
}

static void t_start_fcntl_failure_cleans_up(ctest_t *test) {
    for (size_t failing = 0; failing < 3; failing++) {
        pproc_t proc;
        kit_start(test, &proc);
        int64_t values[3] = {0, 0, 0};
        values[failing] = -EIO;
        pproc_kit_set(K_FCNTL, values, failing + 1u);
        pproc_start_t spec;
        spec_simple(&spec);
        CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_ERR);
        check_parent_cleanup(test, &proc, EIO, 6u);
    }
}

static void t_start_error_pipe_read_failure_cleans_up(ctest_t *test) {
    pproc_t proc;
    pproc_start_t spec;
    kit_pending(test, &proc);
    spec_simple(&spec);
    set_one(K_READ, -EIO);
    CHECK_EQ_I64(test, pproc_start_poll(&proc), PPROC_ERR);
    check_poll_cleanup(test, &proc, EIO, 7u);
}

static void t_start_failed_exec_reports_errno_and_allows_retry(ctest_t *test) {
    pproc_t proc;
    pproc_start_t spec;
    kit_pending(test, &proc);
    spec_simple(&spec);
    int64_t reported = EACCES;
    pproc_kit_set_read_data(&reported, sizeof reported);
    set_one(K_READ, sizeof reported);
    CHECK_EQ_I64(test, pproc_start_poll(&proc), PPROC_ERR);
    check_poll_cleanup(test, &proc, EACCES, 7u);
    pproc_kit_reset();
    CHECK(test, pproc_init(&proc, &pproc_kit_sys, pproc_kit_token_ptr()));
    CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_OK);
    CHECK_EQ_I64(test, pproc_start_poll(&proc), PPROC_OK);
}

static void t_start_cleanup_ignores_kill_and_wait4_failure(ctest_t *test) {
    pproc_t proc;
    pproc_start_t spec;
    kit_pending(test, &proc);
    spec_simple(&spec);
    int64_t reported = EACCES;
    pproc_kit_set_read_data(&reported, sizeof reported);
    set_one(K_READ, sizeof reported);
    set_one(K_KILL, -EPERM);
    set_one(K_WAIT4, -EIO);
    CHECK_EQ_I64(test, pproc_start_poll(&proc), PPROC_ERR);
    check_poll_cleanup(test, &proc, EACCES, 7u);
}

static void t_start_poll_after_recorded_exit_skips_kill_and_reap(ctest_t *test) {
    pproc_t proc;
    kit_pending(test, &proc);
    set_one(K_WAITID, 1);
    set_one(K_WAIT4, K_CHILD_PID);
    pproc_exit_t exit_info;
    CHECK_EQ_I64(test, pproc_poll_exit(&proc, &exit_info), PPROC_OK);
    pproc_kit_state()->event_count = 0;
    int64_t reported = EACCES;
    pproc_kit_set_read_data(&reported, sizeof reported);
    set_one(K_READ, sizeof reported);
    CHECK_EQ_I64(test, pproc_start_poll(&proc), PPROC_ERR);
    CHECK_EQ_I64(test, pproc_error(&proc), EACCES);
    CHECK_EQ_U64(test, pproc_kit_count(K_KILL), 0);
    CHECK_EQ_U64(test, pproc_kit_count(K_WAIT4), 0);
    CHECK_EQ_U64(test, pproc_kit_count(K_CLOSE), 4);
    CHECK_EQ_I64(test, pproc_pid(&proc), -1);
    CHECK_EQ_I64(test, proc.error_fd, -1);
}

static void t_start_pidfd_unavailable_still_starts(ctest_t *test) {
    pproc_t proc;
    kit_start(test, &proc);
    set_one(K_PIDFD_OPEN, -ENOSYS);
    pproc_start_t spec;
    spec_simple(&spec);
    CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_OK);
    CHECK_EQ_I64(test, pproc_start_poll(&proc), PPROC_OK);
    CHECK_EQ_I64(test, pproc_pid(&proc), K_CHILD_PID);
    CHECK_EQ_U64(test, pproc_kit_count(K_PIDFD_OPEN), 1);
}

CTEST_SUITE("posix_proc_start",
    {"init_rejects_each_missing_seam_entry", t_init_rejects_each_missing_seam_entry},
    {"init_real_and_accessors", t_init_real_and_accessors},
    {"start_rejects_bad_arguments_without_a_call", t_start_rejects_bad_arguments_without_a_call},
    {"start_opens_pipes_forks_and_sets_parent_state", t_start_opens_pipes_forks_and_sets_parent_state},
    {"start_poll_end_of_file_completes_start", t_start_poll_end_of_file_completes_start},
    {"start_poll_would_block_and_interrupt_stay_pending",
     t_start_poll_would_block_and_interrupt_stay_pending},
    {"start_poll_rejects_bad_state", t_start_poll_rejects_bad_state},
    {"start_rejects_a_second_start_while_active", t_start_rejects_a_second_start_while_active},
    {"start_getpid_failure_leaves_no_pipe", t_start_getpid_failure_leaves_no_pipe},
    {"start_pipe_failure_closes_only_opened_pipes", t_start_pipe_failure_closes_only_opened_pipes},
    {"start_fork_failure_closes_every_pipe", t_start_fork_failure_closes_every_pipe},
    {"start_setpgid_failure_cleans_up", t_start_setpgid_failure_cleans_up},
    {"start_setpgid_access_denied_starts_without_kill",
     t_start_setpgid_access_denied_starts_without_kill},
    {"start_fcntl_failure_cleans_up", t_start_fcntl_failure_cleans_up},
    {"start_error_pipe_read_failure_cleans_up", t_start_error_pipe_read_failure_cleans_up},
    {"start_failed_exec_reports_errno_and_allows_retry", t_start_failed_exec_reports_errno_and_allows_retry},
    {"start_cleanup_ignores_kill_and_wait4_failure", t_start_cleanup_ignores_kill_and_wait4_failure},
    {"start_poll_after_recorded_exit_skips_kill_and_reap",
     t_start_poll_after_recorded_exit_skips_kill_and_reap},
    {"start_pidfd_unavailable_still_starts", t_start_pidfd_unavailable_still_starts})
