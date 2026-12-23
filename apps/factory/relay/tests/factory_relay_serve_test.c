#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/wait.h>

#include "apps/factory/relay/tests/factory_relay_kit.h"
#include "ctest/ctest.h"

static const char busy_reply[] =
    "HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";

static char *default_args[5] = {
    "factory-relay", "--port", "3128", "--socket", "/run/test.sock"
};

static void serve_order_and_loopback(ctest_t *test) {
    factory_relay_kit_state *state = factory_relay_kit_reset();
    static const uint8_t expected_ip[4] = {127u, 0u, 0u, 1u};
    int32_t code = factory_relay_run(&state->world, 5, default_args);
    CHECK_EQ_I64(test, code, 0);
    CHECK_EQ_STR(test, state->trace, "SRBLF");
    CHECK_EQ_MEM(test, state->bind_ip, 4u, expected_ip, 4u);
    CHECK_EQ_U64(test, state->bind_port, 3128u);
    CHECK_EQ_I64(test, state->backlog, 64);
    CHECK_EQ_U64(test, state->stderr_len, 0u);
}

static void serve_listen_failures(ctest_t *test) {
    for (int step = 0; step < 5; step++) {
        factory_relay_kit_state *state = factory_relay_kit_reset();
        if (step == 0) {
            state->socket_result = -(int64_t)EMFILE;
        } else if (step == 1) {
            state->reuse_result = -(int64_t)EINVAL;
        } else if (step == 2) {
            state->bind_result = -(int64_t)EADDRINUSE;
        } else if (step == 3) {
            state->listen_result = -(int64_t)EACCES;
        } else {
            state->daemon_fork_result = -(int64_t)EAGAIN;
        }
        CHECK_EQ_I64(test, factory_relay_run(&state->world, 5, default_args), 70);
        CHECK(test, state->stderr_len > 0u);
        CHECK(test, strchr(state->stderr_buf, '\n') == state->stderr_buf + state->stderr_len - 1u);
        CHECK_EQ_U64(test, state->closed_count, step == 0 ? 0u : 1u);
    }
}

static void serve_daemon_child_setup(ctest_t *test) {
    factory_relay_kit_state *state = factory_relay_kit_reset();
    state->daemon_fork_result = 0;
    state->listen_wait_limit = 0u;
    CHECK_EQ_I64(test, factory_relay_run(&state->world, 5, default_args), 0);
    CHECK_EQ_U64(test, state->setpgid_calls, 1u);
    CHECK_EQ_I64(test, state->setpgid_pid, 0);
    CHECK_EQ_I64(test, state->setpgid_pgid, 0);
    CHECK_EQ_U64(test, state->open_calls, 1u);
    CHECK_EQ_STR(test, state->open_path, "/dev/null");
    CHECK_EQ_I64(test, state->open_flags, O_RDWR);
    CHECK_EQ_U64(test, state->dup2_count, 3u);
    CHECK_EQ_I64(test, state->dup2_targets[0], 0);
    CHECK_EQ_I64(test, state->dup2_targets[1], 1);
    CHECK_EQ_I64(test, state->dup2_targets[2], 2);
    CHECK(test, factory_relay_kit_closed_fd(state, state->devnull_fd));
    CHECK(test, factory_relay_kit_closed_fd(state, state->listen_fd));
    CHECK_EQ_U64(test, state->exit_count, 1u);
    CHECK_EQ_I64(test, state->exits[0], 0);
}

static void serve_limit_forty(ctest_t *test) {
    factory_relay_kit_state *state = factory_relay_kit_reset();
    state->daemon_fork_result = 0;
    state->listen_wait_limit = 41u;
    state->accept_count = 41u;
    state->conn_fork_count = 41u;
    for (size_t index = 0u; index < 41u; index++) {
        state->accept_results[index] = (int64_t)(10u + index);
        state->conn_fork_results[index] = (int64_t)(500u + index);
    }
    CHECK_EQ_I64(test, factory_relay_run(&state->world, 5, default_args), 0);
    CHECK_EQ_U64(test, state->conn_fork_calls, 40u);
    CHECK_EQ_U64(test, state->busy_len[49], 0u);
    CHECK_EQ_MEM(test, state->busy_buf[50], state->busy_len[50], busy_reply, sizeof busy_reply - 1u);
    CHECK(test, factory_relay_kit_closed_fd(state, 50));
}

static void serve_reaped_makes_room(ctest_t *test) {
    factory_relay_kit_state *state = factory_relay_kit_reset();
    state->daemon_fork_result = 0;
    state->listen_wait_limit = 41u;
    state->accept_count = 41u;
    state->conn_fork_count = 41u;
    state->wait4_count = 41u;
    for (size_t index = 0u; index < 41u; index++) {
        state->accept_results[index] = (int64_t)(10u + index);
        state->conn_fork_results[index] = (int64_t)(600u + index);
        state->wait4_results[index] = index == 40u ? 600 : 0;
    }
    CHECK_EQ_I64(test, factory_relay_run(&state->world, 5, default_args), 0);
    CHECK_EQ_U64(test, state->conn_fork_calls, 41u);
    CHECK_EQ_U64(test, state->busy_len[50], 0u);
    CHECK_EQ_I64(test, state->last_wait4_pid, -1);
    CHECK_EQ_I64(test, state->last_wait4_opts, WNOHANG);
}

static void serve_conn_fork_fails(ctest_t *test) {
    factory_relay_kit_state *state = factory_relay_kit_reset();
    state->daemon_fork_result = 0;
    state->listen_wait_limit = 1u;
    state->accept_count = 1u;
    state->accept_results[0] = 12;
    state->conn_fork_count = 1u;
    state->conn_fork_results[0] = -(int64_t)EAGAIN;
    CHECK_EQ_I64(test, factory_relay_run(&state->world, 5, default_args), 0);
    CHECK_EQ_MEM(test, state->busy_buf[12], state->busy_len[12], busy_reply, sizeof busy_reply - 1u);
    CHECK(test, factory_relay_kit_closed_fd(state, 12));
}

static void serve_unix_unreachable(ctest_t *test) {
    factory_relay_kit_state *state = factory_relay_kit_reset();
    state->daemon_fork_result = 0;
    state->listen_wait_limit = 1u;
    state->accept_count = 1u;
    state->accept_results[0] = 15;
    state->conn_fork_count = 1u;
    state->conn_fork_results[0] = 0;
    state->unix_connect_result = -(int64_t)ENOENT;
    CHECK_EQ_I64(test, factory_relay_run(&state->world, 5, default_args), 0);
    CHECK(test, state->listener_closed);
    CHECK_EQ_STR(test, state->unix_connect_path, "/run/test.sock");
    CHECK_EQ_MEM(test, state->busy_buf[15], state->busy_len[15], busy_reply, sizeof busy_reply - 1u);
    CHECK(test, factory_relay_kit_closed_fd(state, state->unix_fd));
    CHECK(test, factory_relay_kit_closed_fd(state, 15));
    CHECK(test, state->exit_count >= 1u);
    CHECK_EQ_I64(test, state->exits[0], 0);
}

CTEST_SUITE("factory_relay_serve",
            {"order_and_loopback", serve_order_and_loopback},
            {"listen_failures", serve_listen_failures},
            {"daemon_child_setup", serve_daemon_child_setup},
            {"limit_forty", serve_limit_forty},
            {"reaped_makes_room", serve_reaped_makes_room},
            {"conn_fork_fails", serve_conn_fork_fails},
            {"unix_unreachable", serve_unix_unreachable})
