#include <errno.h>
#include <signal.h>
#include <string.h>
#include <sys/prctl.h>

#include "apps/factory/out/src/out_internal.h"
#include "apps/factory/out/tests/out_kit.h"
#include "ctest/ctest.h"

static fout_state_t loop_state;
static fout_world_t loop_world;
static fout_options_t loop_opts;

static void loop_setup(void) {
    static char *prog_argv[2] = {"/usr/bin/docker", NULL};
    kit_reset();
    kit_world(&loop_world);
    loop_opts = (fout_options_t){
        .socket_path = "/run/fake/out.sock",
        .log_path = "/run/fake/proxy.log",
        .each_argv = {"/usr/bin/door", "--word"},
        .most = 1000u,
        .program_argv = prog_argv,
        .program_argc = 1
    };
    memset(&loop_state, 0, sizeof loop_state);
    loop_state.world = &loop_world;
    loop_state.options = &loop_opts;
    loop_state.parent_pid = KIT_PARENT_PID;
}

static void loop_child_order(ctest_t *test) {
    loop_setup();
    int64_t code = fout_child_exec(&loop_world, KIT_PARENT_PID, "/usr/bin/docker", loop_opts.program_argv);
    CHECK_EQ_I64(test, code, FOUT_EXIT_CHILD);
    size_t prctl_idx = kit_find_event(KIT_STEP_PRCTL, 0u);
    size_t ppid_idx = kit_find_event(KIT_STEP_GETPPID, 0u);
    size_t close_idx = kit_find_event(KIT_STEP_CLOSE_RANGE, 0u);
    size_t exec_idx = kit_find_event(KIT_STEP_EXECVE, 0u);
    CHECK(test, prctl_idx != KIT_EV_MAX && ppid_idx != KIT_EV_MAX);
    CHECK(test, close_idx != KIT_EV_MAX && exec_idx != KIT_EV_MAX);
    CHECK(test, prctl_idx < ppid_idx && ppid_idx < close_idx && close_idx < exec_idx);
    CHECK_EQ_I64(test, kit_global.events[prctl_idx].first, PR_SET_PDEATHSIG);
    CHECK_EQ_I64(test, kit_global.events[prctl_idx].second, SIGKILL);
    CHECK_EQ_I64(test, kit_find_event(KIT_STEP_SETPGID, 0u), KIT_EV_MAX);
}

static void loop_proxy_child_order(ctest_t *test) {
    loop_setup();
    int64_t code = fout_proxy_exec(&loop_state, 9);
    CHECK_EQ_I64(test, code, FOUT_EXIT_CHILD);
    size_t prctl_idx = kit_find_event(KIT_STEP_PRCTL, 0u);
    size_t ppid_idx = kit_find_event(KIT_STEP_GETPPID, 0u);
    size_t close_idx = kit_find_event(KIT_STEP_CLOSE_RANGE, 0u);
    size_t exec_idx = kit_find_event(KIT_STEP_EXECVE, 0u);
    CHECK(test, prctl_idx < ppid_idx && ppid_idx < close_idx && close_idx < exec_idx);
    CHECK_EQ_I64(test, kit_find_event(KIT_STEP_SETPGID, 0u), KIT_EV_MAX);
    size_t dup_zero = kit_find_event(KIT_STEP_DUP2, 0u);
    CHECK(test, dup_zero != KIT_EV_MAX && kit_global.events[dup_zero].first == 9);
    CHECK_EQ_I64(test, kit_global.events[dup_zero].second, 0);
}

static void loop_parent_gone_before_exec(ctest_t *test) {
    loop_setup();
    kit_global.ppid_value = KIT_PARENT_PID + 1;
    int64_t code = fout_child_exec(&loop_world, KIT_PARENT_PID, "/usr/bin/docker", loop_opts.program_argv);
    CHECK_EQ_I64(test, code, FOUT_EXIT_CHILD);
    CHECK_EQ_I64(test, kit_find_event(KIT_STEP_EXECVE, 0u), KIT_EV_MAX);
}

static void loop_close_range_enosys(ctest_t *test) {
    loop_setup();
    kit_global.close_range_rc = -ENOSYS;
    int64_t code = fout_child_exec(&loop_world, KIT_PARENT_PID, "/usr/bin/docker", loop_opts.program_argv);
    CHECK_EQ_I64(test, code, FOUT_EXIT_CHILD);
    CHECK(test, kit_find_event(KIT_STEP_CLOSE, 0u) != KIT_EV_MAX);
    CHECK(test, kit_find_event(KIT_STEP_EXECVE, 0u) != KIT_EV_MAX);
}

static void loop_thirty_two_and_busy(ctest_t *test) {
    static const char busy_msg[] =
        "HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
    loop_setup();
    kit_global.next_pid = 300;
    kit_push_fork(200);
    for (int num = 0; num < 33; num++) {
        kit_push_accept(10 + num);
    }
    kit_push_accept(-EAGAIN);
    kit_push_wait(0, 0);
    kit_push_wait(300, 0);
    kit_push_wait(0, 0);
    kit_push_accept(99);
    kit_push_wait(200, 0);
    int64_t code = fout_run(&loop_state, &loop_world, &loop_opts);
    CHECK_EQ_I64(test, code, 0);
    CHECK_EQ_U64(test, loop_state.summary.busy, 1u);
    CHECK_EQ_U64(test, kit_global.send_count, 1u);
    CHECK_EQ_STR(test, kit_global.send_buf, busy_msg);
    CHECK(test, kit_global.unlinked);
    CHECK_EQ_U64(test, kit_global.listen_mode, 0600u);
}

static void loop_exit_codes_and_signals(ctest_t *test) {
    loop_setup();
    kit_push_fork(200);
    kit_push_wait(200, 7 << 8);
    CHECK_EQ_I64(test, fout_run(&loop_state, &loop_world, &loop_opts), 7);
    loop_setup();
    kit_push_fork(200);
    kit_push_wait(200, 9);
    CHECK_EQ_I64(test, fout_run(&loop_state, &loop_world, &loop_opts), 137);
}

static void loop_forward_term_once_and_kill_proxy(ctest_t *test) {
    loop_setup();
    kit_push_fork(200);
    kit_push_fork(301);
    kit_push_accept(15);
    kit_push_sig(SIGTERM);
    kit_push_sig(SIGTERM);
    kit_push_sig(SIGINT);
    kit_push_sig(SIGINT);
    kit_push_wait(0, 0);
    kit_push_wait(200, 0);
    kit_push_wait(0, 0);
    kit_push_wait(301, 9);
    int64_t code = fout_run(&loop_state, &loop_world, &loop_opts);
    CHECK_EQ_I64(test, code, 0);
    CHECK_EQ_U64(test, kit_global.sigterm_seen, 1u);
    CHECK_EQ_U64(test, kit_global.sigint_seen, 1u);
    CHECK_EQ_U64(test, kit_global.sigkill_seen, 1u);
    CHECK(test, kit_global.unlinked);
}

static void loop_fork_fail_program_and_conn(ctest_t *test) {
    loop_setup();
    kit_push_fork(-ENOMEM);
    CHECK_EQ_I64(test, fout_run(&loop_state, &loop_world, &loop_opts), FOUT_EXIT_FAIL);
    CHECK(test, kit_global.stderr_len > 0u);
    CHECK(test, kit_global.unlinked);
    loop_setup();
    kit_push_fork(200);
    kit_push_fork(-EAGAIN);
    kit_push_accept(12);
    kit_push_wait(0, 0);
    kit_push_wait(200, 0);
    CHECK_EQ_I64(test, fout_run(&loop_state, &loop_world, &loop_opts), 0);
    CHECK_EQ_U64(test, kit_global.send_count, 1u);
    CHECK_EQ_U64(test, loop_state.summary.busy, 1u);
}

static void loop_accept_errors_and_eintr(ctest_t *test) {
    loop_setup();
    kit_push_fork(200);
    kit_push_accept(-EINTR);
    kit_push_accept(-ECONNABORTED);
    kit_push_accept(-EMFILE);
    kit_push_sig(-EINTR);
    kit_global.wait_read_rc = -EINTR;
    kit_global.wait_eintr_once = 1;
    kit_global.read_eintr_once = 1;
    kit_global.unlink_eintr_once = 1;
    kit_global.log_exists = false;
    kit_push_wait(0, 0);
    kit_push_wait(0, 0);
    kit_push_wait(200, 0);
    CHECK_EQ_I64(test, fout_run(&loop_state, &loop_world, &loop_opts), 0);
    CHECK(test, kit_global.unlinked);
    CHECK_EQ_U64(test, kit_global.last_timeout_ms, FOUT_WAIT_MSEC);
    CHECK(test, strstr(kit_global.stderr_buf, "network: no connection was asked for\n") != NULL);
}

static void loop_requests_of_a_run_are_limited(ctest_t *test) {
    loop_setup();
    loop_opts.most = 2u;
    kit_push_fork(200);
    kit_push_fork(301);
    kit_push_fork(302);
    kit_push_accept(15);
    kit_push_accept(16);
    kit_push_accept(17);
    kit_push_wait(0, 0);
    kit_push_wait(301, 0);
    kit_push_wait(302, 0);
    kit_push_wait(200, 0);
    CHECK_EQ_I64(test, fout_run(&loop_state, &loop_world, &loop_opts), 0);
    CHECK_EQ_U64(test, loop_state.summary.over, 1u);
    CHECK_EQ_U64(test, loop_state.summary.busy, 0u);
    CHECK(test, strstr(kit_global.send_buf, "HTTP/1.1 403 Forbidden\r\n") == kit_global.send_buf);
    const char *body = strstr(kit_global.send_buf, "\r\n\r\n");
    CHECK(test, body != NULL && strlen(body + 4) == 48u);
    CHECK(test, strstr(kit_global.send_buf, "Content-Length: 48\r\n") != NULL);
    CHECK(test, strstr(kit_global.stderr_buf, "network: 1 refused, the run had used all its requests\n") != NULL);
}

static void loop_lost_program_is_no_success(ctest_t *test) {
    loop_setup();
    kit_push_fork(200);
    kit_push_wait(-ECHILD, 0);
    CHECK_EQ_I64(test, fout_run(&loop_state, &loop_world, &loop_opts), FOUT_EXIT_FAIL);
    CHECK(test, strstr(kit_global.stderr_buf, "factory-out: cannot wait for program\n") != NULL);
    CHECK(test, kit_global.unlinked);
}

static void loop_run_with_log(void) {
    kit_push_fork(200);
    kit_push_wait(200, 0);
    (void)fout_run(&loop_state, &loop_world, &loop_opts);
}

static void loop_log_not_read_whole(ctest_t *test) {
    static const char partial[] = "network: the log was not read to its end\n";
    loop_setup();
    loop_run_with_log();
    CHECK(test, strstr(kit_global.stderr_buf, partial) == NULL);
    loop_setup();
    kit_global.log_open_rc = -EACCES;
    loop_run_with_log();
    CHECK(test, strstr(kit_global.stderr_buf, partial) != NULL);
    CHECK(test, strstr(kit_global.stderr_buf, "no connection") == NULL);
    loop_setup();
    kit_global.log_read_rc = -EIO;
    loop_run_with_log();
    CHECK(test, strstr(kit_global.stderr_buf, partial) != NULL);
    loop_setup();
    kit_global.log_endless = true;
    loop_run_with_log();
    CHECK(test, strstr(kit_global.stderr_buf, partial) != NULL);
}

static void loop_listen_failure(ctest_t *test) {
    loop_setup();
    kit_global.listen_rc = -EACCES;
    CHECK_EQ_I64(test, fout_run(&loop_state, &loop_world, &loop_opts), FOUT_EXIT_FAIL);
    CHECK(test, kit_global.stderr_len > 0u);
    CHECK_EQ_I64(test, kit_find_event(KIT_STEP_FORK, 0u), KIT_EV_MAX);
}

CTEST_SUITE("out_loop",
    {"child_order", loop_child_order},
    {"proxy_child_order", loop_proxy_child_order},
    {"parent_gone_before_exec", loop_parent_gone_before_exec},
    {"close_range_enosys", loop_close_range_enosys},
    {"thirty_two_and_busy", loop_thirty_two_and_busy},
    {"exit_codes_and_signals", loop_exit_codes_and_signals},
    {"forward_term_once_and_kill_proxy", loop_forward_term_once_and_kill_proxy},
    {"fork_fail_program_and_conn", loop_fork_fail_program_and_conn},
    {"accept_errors_and_eintr", loop_accept_errors_and_eintr},
    {"requests_of_a_run_are_limited", loop_requests_of_a_run_are_limited},
    {"lost_program_is_no_success", loop_lost_program_is_no_success},
    {"log_not_read_whole", loop_log_not_read_whole},
    {"listen_failure", loop_listen_failure})
