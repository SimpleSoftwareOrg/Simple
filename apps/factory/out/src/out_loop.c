#include <errno.h>
#include <signal.h>
#include <string.h>
#include <sys/wait.h>

#include "apps/factory/out/src/out_internal.h"

static const char fout_busy_reply[] =
    "HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
static const char fout_over_reply[] =
    "HTTP/1.1 403 Forbidden\r\nContent-Type: text/plain\r\nContent-Length: 48\r\nConnection: close\r\n\r\n"
    "This run has used all the requests it may make.\n";
static const char fout_err_listen[] = "factory-out: cannot listen on socket\n";
static const char fout_err_start[] = "factory-out: cannot start program\n";
static const char fout_err_lost[] = "factory-out: cannot wait for program\n";
static const char fout_err_sig[] = "factory-out: cannot block signals\n";
static char fout_summary_text[FOUT_SUMMARY_MAX];

int64_t fout_write_all(const fout_world_t *world, int32_t desc, const char *buf, size_t len) {
    size_t sent = 0u;
    while (sent < len) {
        int64_t put = world->proc->write(world->proc_ctx, desc, buf + sent, len - sent);
        if (put == -(int64_t)EINTR) {
            continue;
        }
        if (put <= 0) {
            return put < 0 ? put : -(int64_t)EIO;
        }
        sent += (size_t)put;
    }
    return 0;
}

int64_t fout_write_reply(const punix_sys_t *unix_sys, void *unix_ctx, int32_t conn, const char *reply) {
    size_t len = strlen(reply);
    size_t sent = 0u;
    uint32_t agains = 0u;
    while (sent < len) {
        int64_t put = unix_sys->send(unix_ctx, conn, reply + sent, len - sent);
        if (put == -(int64_t)EINTR) {
            continue;
        }
        if (put == -(int64_t)EAGAIN && agains < 4u) {
            agains++;
            continue;
        }
        if (put <= 0) {
            return put < 0 ? put : -(int64_t)EIO;
        }
        sent += (size_t)put;
    }
    return 0;
}

static void fout_unlink_socket(const fout_state_t *state) {
    int64_t res;
    do {
        res = state->world->unix_sys->unlink(state->world->unix_ctx, state->options->socket_path);
    } while (res == -(int64_t)EINTR);
}

static void fout_kill_retry(const fout_world_t *world, int64_t pid, int32_t sig) {
    int64_t res;
    do {
        res = world->proc->kill(world->proc_ctx, pid, sig);
    } while (res == -(int64_t)EINTR);
}

static int64_t fout_fail_start(fout_state_t *state, const char *msg) {
    if (punix_is_listening(&state->listener)) {
        (void)punix_close(&state->listener);
        fout_unlink_socket(state);
    }
    (void)fout_write_all(state->world, 2, msg, strlen(msg));
    return FOUT_EXIT_FAIL;
}

static bool fout_start_listen(fout_state_t *state) {
    punix_slots_t slots = {state->slot_fds, state->wait_fds, 1u};
    if (!punix_init(&state->listener, state->world->unix_sys, state->world->unix_ctx, slots)) {
        return false;
    }
    return punix_listen(&state->listener, state->options->socket_path, 0600u) == PUNIX_OK;
}

static int64_t fout_block_signals(const fout_state_t *state) {
    int64_t res;
    do {
        res = state->world->sig->block_end(state->world->sig_ctx);
    } while (res == -(int64_t)EINTR);
    return res;
}

static int64_t fout_start_program(fout_state_t *state) {
    if (fout_block_signals(state) < 0) {
        return fout_fail_start(state, fout_err_sig);
    }
    state->parent_pid = state->world->proc->getpid(state->world->proc_ctx);
    if (state->parent_pid < 0) {
        return fout_fail_start(state, fout_err_start);
    }
    int64_t pid = state->world->proc->fork(state->world->proc_ctx);
    if (pid < 0) {
        return fout_fail_start(state, fout_err_start);
    }
    if (pid == 0) {
        return fout_child_exec(state->world, state->parent_pid, state->options->program_argv[0],
                               state->options->program_argv);
    }
    state->program_pid = pid;
    return 0;
}

static void fout_remove_proxy(fout_state_t *state, int64_t pid) {
    for (uint32_t idx = 0; idx < state->proxy_count; idx++) {
        if (state->proxy_pids[idx] == pid) {
            state->proxy_count--;
            state->proxy_pids[idx] = state->proxy_pids[state->proxy_count];
            return;
        }
    }
}

static void fout_poll_signals(fout_state_t *state) {
    while (true) {
        int64_t sig = state->world->sig->next_end(state->world->sig_ctx);
        if (sig == -(int64_t)EINTR) {
            continue;
        }
        if (sig <= 0) {
            return;
        }
        if (sig == SIGTERM && !state->sent_term) {
            state->sent_term = true;
            fout_kill_retry(state->world, state->program_pid, SIGTERM);
        } else if (sig == SIGINT && !state->sent_int) {
            state->sent_int = true;
            fout_kill_retry(state->world, state->program_pid, SIGINT);
        }
    }
}

static int64_t fout_wait_once(const fout_state_t *state, int32_t opts, pproc_wait_t *waited) {
    int64_t pid;
    do {
        pid = state->world->proc->wait4(state->world->proc_ctx, -1, opts, waited);
    } while (pid == -(int64_t)EINTR);
    return pid;
}

static bool fout_reap(fout_state_t *state, bool wait_all) {
    pproc_wait_t waited;
    int32_t opts = wait_all ? 0 : WNOHANG;
    while (true) {
        int64_t pid = fout_wait_once(state, opts, &waited);
        if (pid <= 0) {
            return pid == 0;
        }
        if (pid == state->program_pid) {
            state->program_exited = true;
            state->program_status = waited.status;
        } else {
            fout_remove_proxy(state, pid);
        }
        if (wait_all && state->proxy_count == 0u) {
            return true;
        }
    }
}

static void fout_refuse_conn(const fout_state_t *state, int32_t conn, const char *reply, uint64_t *counter) {
    (void)fout_write_reply(state->world->unix_sys, state->world->unix_ctx, conn, reply);
    (void)state->world->unix_sys->close(state->world->unix_ctx, conn);
    *counter += 1u;
}

static bool fout_turned_away(fout_state_t *state, int32_t conn) {
    if (state->started >= state->options->most) {
        fout_refuse_conn(state, conn, fout_over_reply, &state->summary.over);
        return true;
    }
    if (state->proxy_count >= FOUT_MAX_PROXY) {
        fout_refuse_conn(state, conn, fout_busy_reply, &state->summary.busy);
        return true;
    }
    return false;
}

static void fout_handle_conn(fout_state_t *state, int32_t conn) {
    if (fout_turned_away(state, conn)) {
        return;
    }
    int64_t pid = state->world->proc->fork(state->world->proc_ctx);
    if (pid < 0) {
        fout_refuse_conn(state, conn, fout_busy_reply, &state->summary.busy);
        return;
    }
    if (pid == 0) {
        (void)fout_proxy_exec(state, conn);
        return;
    }
    (void)state->world->unix_sys->close(state->world->unix_ctx, conn);
    state->proxy_pids[state->proxy_count] = pid;
    state->proxy_count += 1u;
    state->started += 1u;
}

static void fout_accept_burst(fout_state_t *state) {
    while (true) {
        int64_t conn = state->world->unix_sys->accept(state->world->unix_ctx, state->listener.lfd);
        if (conn == -(int64_t)EINTR) {
            continue;
        }
        int32_t conn32 = 0;
        if (!pproc_int32_of(conn, &conn32) || conn32 < 0) {
            return;
        }
        fout_handle_conn(state, conn32);
    }
}

static int64_t fout_decode_exit(int32_t status) {
    uint32_t raw = (uint32_t)status;
    uint32_t sig = raw & 127u;
    if (sig == 0u) {
        return (int64_t)((raw >> 8u) & 255u);
    }
    if (sig != 127u) {
        return (int64_t)FOUT_EXIT_SIG_BASE + (int64_t)sig;
    }
    return 1;
}

static void fout_stop_proxies(fout_state_t *state) {
    for (uint32_t idx = 0; idx < state->proxy_count; idx++) {
        fout_kill_retry(state->world, state->proxy_pids[idx], SIGKILL);
    }
    if (state->proxy_count > 0u) {
        (void)fout_reap(state, true);
    }
}

static void fout_say_summary(fout_state_t *state) {
    fout_count_read_file(state->world->proc, state->world->proc_ctx, state->options->log_path, &state->summary);
    size_t len = fout_count_format(&state->summary, fout_summary_text, sizeof fout_summary_text);
    if (len > 0u) {
        (void)fout_write_all(state->world, 2, fout_summary_text, len);
    }
}

static int64_t fout_shutdown(fout_state_t *state) {
    if (punix_is_listening(&state->listener)) {
        (void)punix_close(&state->listener);
    }
    fout_stop_proxies(state);
    fout_unlink_socket(state);
    fout_say_summary(state);
    if (!state->program_exited) {
        (void)fout_write_all(state->world, 2, fout_err_lost, strlen(fout_err_lost));
        return FOUT_EXIT_FAIL;
    }
    return fout_decode_exit(state->program_status);
}

static void fout_main_loop(fout_state_t *state) {
    while (!state->program_exited) {
        fout_poll_signals(state);
        if (!fout_reap(state, false) || state->program_exited) {
            break;
        }
        int watch_fd = state->listener.lfd;
        int64_t ready = state->world->unix_sys->wait_readable(state->world->unix_ctx, &watch_fd, 1u, FOUT_WAIT_MSEC);
        if (ready > 0) {
            fout_accept_burst(state);
        }
    }
}

int64_t fout_run(fout_state_t *state, const fout_world_t *world, const fout_options_t *options) {
    memset(state, 0, sizeof *state);
    state->world = world;
    state->options = options;
    fout_count_reset(&state->summary);
    if (!fout_start_listen(state)) {
        return fout_fail_start(state, fout_err_listen);
    }
    int64_t started = fout_start_program(state);
    if (started != 0) {
        return started;
    }
    fout_main_loop(state);
    return fout_shutdown(state);
}
