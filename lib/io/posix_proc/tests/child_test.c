#include <asm/fcntl.h>
#include <errno.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/resource.h>

#include "ctest/ctest.h"
#include "lib/io/posix_proc/posix_proc.h"
#include "lib/io/posix_proc/tests/kit.h"

typedef struct child_failure_t {
    int kind;
    int64_t values[4];
    size_t count;
    int expected_error;
} child_failure_t;

static const child_failure_t CHILD_FAILURES[] = {
    {K_SIGPROCMASK_RESET, {-EPERM}, 1u, EPERM},
    {K_SIGACTION_DEFAULT, {-EPERM}, 1u, EPERM},
    {K_PRCTL, {-EACCES}, 1u, EACCES},
    {K_GETPPID, {-EIO}, 1u, EIO},
    {K_GETPPID, {K_PARENT_PID + 1}, 1u, ESRCH},
    {K_SETPGID, {-EPERM}, 1u, EPERM},
    {K_FCHDIR, {-EIO}, 1u, EIO},
    {K_OPEN, {-ENOENT}, 1u, ENOENT},
    {K_DUP2, {-EPERM}, 1u, EPERM},
    {K_DUP2, {0, -EPERM}, 2u, EPERM},
    {K_DUP2, {0, 0, -EPERM}, 3u, EPERM},
    {K_SETRLIMIT, {-EPERM}, 1u, EPERM},
    {K_SETRLIMIT, {0, -EPERM}, 2u, EPERM},
    {K_SETRLIMIT, {0, 0, -EPERM}, 3u, EPERM},
    {K_SETRLIMIT, {0, 0, 0, -EPERM}, 4u, EPERM},
    {K_CLOSE_RANGE, {-EIO}, 1u, EIO},
    {K_CLOSE_RANGE, {0, -EIO}, 2u, EIO},
    {K_EXECVE, {-EACCES}, 1u, EACCES},
    {K_EXECVE, {0}, 1u, EIO}
};

static void spec_child(pproc_start_t *spec, uint64_t memory_bytes, uint64_t cpu_ms, uint64_t process_count) {
    static char *const words[] = {"echo", "hello", NULL};
    static char *const environment[] = {"SIMPLE_PROC_TEST=1", NULL};
    *spec = (pproc_start_t){"/bin/echo", words, environment, 3, {memory_bytes, cpu_ms, process_count}};
}

static void child_prepare(ctest_t *test, pproc_t *proc) {
    pproc_kit_reset();
    int64_t zero = 0;
    pproc_kit_set(K_FORK, &zero, 1u);
    CHECK(test, pproc_init(proc, &pproc_kit_sys, pproc_kit_token_ptr()));
}

static void check_reported(ctest_t *test, int expected_error) {
    kit_state_t *state = pproc_kit_state();
    size_t write_index = pproc_kit_nth(K_WRITE, 0);
    size_t exit_index = pproc_kit_nth(K_EXIT, 0);
    CHECK(test, write_index != K_EVENT_MAX && exit_index != K_EVENT_MAX);
    if (write_index == K_EVENT_MAX || exit_index == K_EVENT_MAX) {
        return;
    }
    CHECK_EQ_I64(test, state->events[write_index].first, 15);
    CHECK_EQ_I64(test, state->events[write_index].second, (int64_t)sizeof(int64_t));
    CHECK_EQ_I64(test, state->events[write_index].third, expected_error);
    CHECK_EQ_I64(test, state->events[exit_index].first, 127);
}

static size_t signal_count(kit_state_t *state, int signal_number) {
    size_t count = 0;
    for (size_t index = 0; index < state->event_count; index++) {
        if (state->events[index].kind == K_SIGACTION_DEFAULT &&
            state->events[index].first == signal_number) {
            count++;
        }
    }
    return count;
}

static void run_child_default(ctest_t *test, pproc_t *proc, pproc_start_t *spec) {
    child_prepare(test, proc);
    spec_child(spec, 12345u, 2501u, 7u);
    CHECK_EQ_I64(test, pproc_start(proc, spec), PPROC_ERR);
}

static void run_child_failure(ctest_t *test, const child_failure_t *item) {
    pproc_t proc;
    child_prepare(test, &proc);
    pproc_start_t spec;
    spec_child(&spec, 1000u, 1000u, 4u);
    pproc_kit_set(item->kind, item->values, item->count);
    CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_ERR);
    check_reported(test, item->expected_error);
}

static void t_child_resets_signals_then_sets_pdeathsig_and_group(ctest_t *test) {
    pproc_t proc;
    pproc_start_t spec;
    run_child_default(test, &proc, &spec);
    kit_state_t *state = pproc_kit_state();
    CHECK_EQ_U64(test, pproc_kit_count(K_SIGPROCMASK_RESET), 1);
    CHECK_EQ_U64(test, pproc_kit_count(K_SIGACTION_DEFAULT), 60);
    CHECK_EQ_U64(test, signal_count(state, SIGKILL), 0);
    CHECK_EQ_U64(test, signal_count(state, SIGSTOP), 0);
    CHECK_EQ_U64(test, signal_count(state, 32), 0);
    CHECK_EQ_U64(test, signal_count(state, 33), 0);
    CHECK_EQ_U64(test, signal_count(state, SIGTERM), 1);
    size_t fork_index = pproc_kit_nth(K_FORK, 0);
    CHECK_EQ_I64(test, state->events[fork_index + 1u].kind, K_SIGPROCMASK_RESET);
    size_t prctl_index = pproc_kit_nth(K_PRCTL, 0);
    size_t getppid_index = pproc_kit_nth(K_GETPPID, 0);
    size_t setpgid_index = pproc_kit_nth(K_SETPGID, 0);
    CHECK(test, pproc_kit_nth(K_SIGACTION_DEFAULT, 59) < prctl_index && prctl_index < getppid_index &&
                 getppid_index < setpgid_index);
    CHECK_EQ_I64(test, state->events[prctl_index].first, PR_SET_PDEATHSIG);
    CHECK_EQ_I64(test, state->events[prctl_index].second, SIGKILL);
    CHECK_EQ_I64(test, state->events[setpgid_index].first, 0);
    CHECK_EQ_I64(test, state->events[setpgid_index].second, 0);
}

static void t_child_sets_cwd_and_stdio_and_limits(ctest_t *test) {
    pproc_t proc;
    pproc_start_t spec;
    run_child_default(test, &proc, &spec);
    kit_state_t *state = pproc_kit_state();
    size_t fchdir_index = pproc_kit_nth(K_FCHDIR, 0);
    CHECK_EQ_I64(test, state->events[fchdir_index].first, 3);
    CHECK_EQ_STR(test, state->open_path, "/dev/null");
    size_t open_index = pproc_kit_nth(K_OPEN, 0);
    CHECK_EQ_I64(test, state->events[open_index].first, O_RDONLY);
    size_t dup_index = pproc_kit_nth(K_DUP2, 0);
    CHECK_EQ_I64(test, state->events[dup_index].first, 20);
    CHECK_EQ_I64(test, state->events[dup_index].second, 0);
    CHECK_EQ_I64(test, state->events[dup_index + 1u].first, 11);
    CHECK_EQ_I64(test, state->events[dup_index + 1u].second, 1);
    CHECK_EQ_I64(test, state->events[dup_index + 2u].first, 13);
    CHECK_EQ_I64(test, state->events[dup_index + 2u].second, 2);
    size_t limit_index = pproc_kit_nth(K_SETRLIMIT, 0);
    CHECK_EQ_I64(test, state->events[limit_index].first, RLIMIT_AS);
    CHECK_EQ_I64(test, state->events[limit_index].second, 12345);
    CHECK_EQ_I64(test, state->events[limit_index + 1u].first, RLIMIT_CPU);
    CHECK_EQ_I64(test, state->events[limit_index + 1u].second, 3);
    CHECK_EQ_I64(test, state->events[limit_index + 1u].third, 3);
    CHECK_EQ_I64(test, state->events[limit_index + 2u].first, RLIMIT_NPROC);
    CHECK_EQ_I64(test, state->events[limit_index + 2u].second, 7);
    CHECK_EQ_I64(test, state->events[limit_index + 3u].first, RLIMIT_CORE);
    CHECK_EQ_I64(test, state->events[limit_index + 3u].second, 0);
}

static void t_child_closes_other_descriptors_around_error_pipe(ctest_t *test) {
    pproc_t proc;
    pproc_start_t spec;
    run_child_default(test, &proc, &spec);
    kit_state_t *state = pproc_kit_state();
    size_t close_index = pproc_kit_nth(K_CLOSE_RANGE, 0);
    CHECK_EQ_U64(test, pproc_kit_count(K_CLOSE_RANGE), 2);
    CHECK_EQ_I64(test, state->events[close_index].first, 3);
    CHECK_EQ_I64(test, state->events[close_index].second, 14);
    CHECK_EQ_I64(test, state->events[close_index + 1u].first, 16);
    CHECK_EQ_I64(test, state->events[close_index + 1u].second, (int64_t)UINT32_MAX);
}

static void t_child_exec_failure_writes_errno_and_exits_127(ctest_t *test) {
    pproc_t proc;
    pproc_start_t spec;
    run_child_default(test, &proc, &spec);
    CHECK_EQ_STR(test, pproc_kit_state()->exec_path, "/bin/echo");
    CHECK_EQ_U64(test, pproc_kit_count(K_EXECVE), 1);
    check_reported(test, ENOENT);
}

static void t_child_passes_argv_and_environment_pointers(ctest_t *test) {
    pproc_t proc;
    pproc_start_t spec;
    run_child_default(test, &proc, &spec);
    kit_state_t *state = pproc_kit_state();
    CHECK(test, state->exec_argv == spec.argv);
    CHECK(test, state->exec_environment == spec.environment);
}

static void t_child_sets_only_core_when_other_limits_are_zero(ctest_t *test) {
    pproc_t proc;
    child_prepare(test, &proc);
    pproc_start_t spec;
    spec_child(&spec, 0u, 0u, 0u);
    CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_ERR);
    kit_state_t *state = pproc_kit_state();
    CHECK_EQ_U64(test, pproc_kit_count(K_SETRLIMIT), 1);
    size_t limit_index = pproc_kit_nth(K_SETRLIMIT, 0);
    CHECK_EQ_I64(test, state->events[limit_index].first, RLIMIT_CORE);
    CHECK_EQ_I64(test, state->events[limit_index].second, 0);
    CHECK_EQ_I64(test, state->events[limit_index].third, 0);
    check_reported(test, ENOENT);
}

static void t_child_failure_paths_report_errno(ctest_t *test) {
    for (size_t index = 0; index < sizeof CHILD_FAILURES / sizeof CHILD_FAILURES[0]; index++) {
        run_child_failure(test, &CHILD_FAILURES[index]);
    }
}

static void t_child_close_range_enosys_falls_back_to_close_loop(ctest_t *test) {
    pproc_t proc;
    child_prepare(test, &proc);
    int64_t enosys = -ENOSYS;
    pproc_kit_set(K_CLOSE_RANGE, &enosys, 1u);
    int64_t close_failure = -EIO;
    pproc_kit_set(K_CLOSE, &close_failure, 1u);
    pproc_kit_state()->rlimit_value = 17u;
    pproc_start_t spec;
    spec_child(&spec, 0u, 0u, 0u);
    CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_ERR);
    CHECK_EQ_U64(test, pproc_kit_count(K_CLOSE), 14);
    CHECK_EQ_U64(test, pproc_kit_count(K_GETRLIMIT), 1);
    kit_state_t *state = pproc_kit_state();
    for (size_t index = 0; index < state->event_count; index++) {
        if (state->events[index].kind == K_CLOSE) {
            CHECK(test, state->events[index].first != 15);
        }
    }
    check_reported(test, ENOENT);
}

static void t_child_close_loop_getrlimit_failure_reports_errno(ctest_t *test) {
    pproc_t proc;
    child_prepare(test, &proc);
    int64_t enosys = -ENOSYS;
    pproc_kit_set(K_CLOSE_RANGE, &enosys, 1u);
    int64_t failure = -EIO;
    pproc_kit_set(K_GETRLIMIT, &failure, 1u);
    pproc_start_t spec;
    spec_child(&spec, 0u, 0u, 0u);
    CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_ERR);
    check_reported(test, EIO);
}

static void t_child_write_and_exit_failures_are_ignored(ctest_t *test) {
    pproc_t proc;
    child_prepare(test, &proc);
    int64_t write_failure = -EPIPE;
    int64_t exit_failure = -EIO;
    pproc_kit_set(K_WRITE, &write_failure, 1u);
    pproc_kit_set(K_EXIT, &exit_failure, 1u);
    pproc_start_t spec;
    spec_child(&spec, 0u, 0u, 0u);
    CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_ERR);
    check_reported(test, ENOENT);
}

static void t_child_resumes_as_parent_when_the_seam_execve_returns_a_pid(ctest_t *test) {
    pproc_t proc;
    child_prepare(test, &proc);
    int64_t child_pid = K_CHILD_PID;
    pproc_kit_set(K_EXECVE, &child_pid, 1u);
    pproc_start_t spec;
    spec_child(&spec, 0u, 0u, 0u);
    CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_OK);
    CHECK_EQ_I64(test, pproc_pid(&proc), K_CHILD_PID);
    CHECK_EQ_U64(test, pproc_kit_count(K_WRITE), 0);
    CHECK_EQ_U64(test, pproc_kit_count(K_EXIT), 0);
    CHECK_EQ_U64(test, pproc_kit_count(K_PIDFD_OPEN), 1);
}

static void t_child_resumes_as_parent_when_the_seam_exit_returns_a_pid(ctest_t *test) {
    pproc_t proc;
    child_prepare(test, &proc);
    int64_t child_pid = K_CHILD_PID;
    pproc_kit_set(K_EXIT, &child_pid, 1u);
    pproc_start_t spec;
    spec_child(&spec, 0u, 0u, 0u);
    CHECK_EQ_I64(test, pproc_start(&proc, &spec), PPROC_OK);
    CHECK_EQ_I64(test, pproc_pid(&proc), K_CHILD_PID);
    check_reported(test, ENOENT);
}

CTEST_SUITE("posix_proc_child",
    {"child_resets_signals_then_sets_pdeathsig_and_group", t_child_resets_signals_then_sets_pdeathsig_and_group},
    {"child_sets_cwd_and_stdio_and_limits", t_child_sets_cwd_and_stdio_and_limits},
    {"child_closes_other_descriptors_around_error_pipe", t_child_closes_other_descriptors_around_error_pipe},
    {"child_exec_failure_writes_errno_and_exits_127", t_child_exec_failure_writes_errno_and_exits_127},
    {"child_passes_argv_and_environment_pointers", t_child_passes_argv_and_environment_pointers},
    {"child_sets_only_core_when_other_limits_are_zero", t_child_sets_only_core_when_other_limits_are_zero},
    {"child_failure_paths_report_errno", t_child_failure_paths_report_errno},
    {"child_close_range_enosys_falls_back_to_close_loop", t_child_close_range_enosys_falls_back_to_close_loop},
    {"child_close_loop_getrlimit_failure_reports_errno", t_child_close_loop_getrlimit_failure_reports_errno},
    {"child_write_and_exit_failures_are_ignored", t_child_write_and_exit_failures_are_ignored},
    {"child_resumes_as_parent_when_the_seam_execve_returns_a_pid",
     t_child_resumes_as_parent_when_the_seam_execve_returns_a_pid},
    {"child_resumes_as_parent_when_the_seam_exit_returns_a_pid",
     t_child_resumes_as_parent_when_the_seam_exit_returns_a_pid})
