#include <errno.h>
#include <string.h>

#include "apps/factory/relay/tests/factory_relay_kit.h"

static factory_relay_kit_state kit_storage;

static void kit_trace(factory_relay_kit_state *state, char code) {
    if (state->trace_len + 1u < sizeof state->trace) {
        state->trace[state->trace_len] = code;
        state->trace_len++;
        state->trace[state->trace_len] = '\0';
    }
}

static void kit_record_close(factory_relay_kit_state *state, int32_t target_fd) {
    if (state->closed_count < FACTORY_RELAY_KIT_CLOSED) {
        state->closed_fds[state->closed_count] = target_fd;
        state->closed_count++;
    }
    if (target_fd == state->listen_fd) {
        state->listener_closed = true;
    }
}

static factory_relay_kit_end *kit_end_for(factory_relay_kit_state *state, int sock_fd) {
    return sock_fd == state->unix_fd ? &state->unix_end : &state->client_end;
}

static int64_t kit_listen_socket(void *ctx) {
    factory_relay_kit_state *state = ctx;
    kit_trace(state, 'S');
    return state->socket_result;
}

static int64_t kit_listen_reuse(void *ctx, int sock_fd) {
    factory_relay_kit_state *state = ctx;
    (void)sock_fd;
    kit_trace(state, 'R');
    return state->reuse_result;
}

static int64_t kit_listen_bind(void *ctx, int sock_fd, const uint8_t addr[4], uint16_t port) {
    factory_relay_kit_state *state = ctx;
    (void)sock_fd;
    kit_trace(state, 'B');
    memcpy(state->bind_ip, addr, 4u);
    state->bind_port = port;
    return state->bind_result;
}

static int64_t kit_listen_listen(void *ctx, int sock_fd, int backlog) {
    factory_relay_kit_state *state = ctx;
    (void)sock_fd;
    kit_trace(state, 'L');
    state->backlog = (int32_t)backlog;
    return state->listen_result;
}

static int64_t kit_listen_getsockname(void *ctx, int sock_fd, uint16_t *port) {
    factory_relay_kit_state *state = ctx;
    (void)sock_fd;
    *port = state->bind_port;
    return 0;
}

static int64_t kit_listen_accept(void *ctx, int sock_fd) {
    factory_relay_kit_state *state = ctx;
    (void)sock_fd;
    kit_trace(state, 'A');
    state->accept_calls++;
    if (state->accept_pos >= state->accept_count) {
        return -(int64_t)EAGAIN;
    }
    int64_t result = state->accept_results[state->accept_pos];
    state->accept_pos++;
    return result;
}

static int64_t kit_recv_from(factory_relay_kit_end *source, factory_relay_kit_end *dest, void *buf, size_t cap) {
    source->recv_calls++;
    if (dest->pending_write) {
        source->recv_while_pending = true;
    }
    if (source->read_eintr > 0u) {
        source->read_eintr--;
        return -(int64_t)EINTR;
    }
    if (source->read_eagain > 0u) {
        source->read_eagain--;
        return -(int64_t)EAGAIN;
    }
    if (source->read_error < 0) {
        return source->read_error;
    }
    size_t left = source->input_len - source->input_pos;
    if (left == 0u) {
        return 0;
    }
    size_t take = left < cap ? left : cap;
    if (source->read_chunk > 0u && take > source->read_chunk) {
        take = source->read_chunk;
    }
    memcpy(buf, source->input + source->input_pos, take);
    source->input_pos += take;
    return (int64_t)take;
}

static int64_t kit_send_into(factory_relay_kit_end *dest, const void *buf, size_t len) {
    dest->send_calls++;
    if (dest->write_eintr > 0u) {
        dest->write_eintr--;
        dest->pending_write = true;
        return -(int64_t)EINTR;
    }
    if (dest->write_eagain > 0u) {
        dest->write_eagain--;
        dest->pending_write = true;
        return -(int64_t)EAGAIN;
    }
    if (dest->write_zero > 0u) {
        dest->write_zero--;
        dest->pending_write = true;
        return 0;
    }
    if (dest->write_error < 0) {
        return dest->write_error;
    }
    size_t take = dest->write_chunk > 0u && len > dest->write_chunk ? dest->write_chunk : len;
    if (dest->output_len + take <= FACTORY_RELAY_KIT_DATA) {
        memcpy(dest->output + dest->output_len, buf, take);
        dest->output_len += take;
    }
    dest->pending_write = take < len;
    return (int64_t)take;
}

static int64_t kit_record_busy(factory_relay_kit_state *state, int sock_fd, const void *buf, size_t len) {
    if (sock_fd < 0 || sock_fd >= FACTORY_RELAY_KIT_SLOTS) {
        return -(int64_t)EBADF;
    }
    size_t used = state->busy_len[sock_fd];
    size_t room = FACTORY_RELAY_KIT_BUSY - used;
    size_t take = len < room ? len : room;
    memcpy(state->busy_buf[sock_fd] + used, buf, take);
    state->busy_len[sock_fd] = used + take;
    return (int64_t)len;
}

static int64_t kit_listen_recv(void *ctx, int sock_fd, void *buf, size_t cap) {
    factory_relay_kit_state *state = ctx;
    (void)sock_fd;
    return kit_recv_from(&state->client_end, &state->unix_end, buf, cap);
}

static int64_t kit_listen_send(void *ctx, int sock_fd, const void *buf, size_t len) {
    factory_relay_kit_state *state = ctx;
    if (!state->pump_mode) {
        return kit_record_busy(state, sock_fd, buf, len);
    }
    return kit_send_into(&state->client_end, buf, len);
}

static int64_t kit_listen_close(void *ctx, int sock_fd) {
    factory_relay_kit_state *state = ctx;
    kit_trace(state, 'C');
    kit_record_close(state, (int32_t)sock_fd);
    return 0;
}

static int64_t kit_listen_wait(void *ctx, const int *fds, size_t count, uint32_t timeout_ms) {
    factory_relay_kit_state *state = ctx;
    (void)fds;
    (void)count;
    (void)timeout_ms;
    state->listen_wait_calls++;
    if (state->listen_wait_calls > state->listen_wait_limit) {
        return state->listen_wait_error < 0 ? state->listen_wait_error : -(int64_t)ECANCELED;
    }
    return 1;
}

static int64_t kit_listen_wait_fd(void *ctx, int sock_fd, bool want_write, uint32_t timeout_ms) {
    (void)ctx;
    (void)sock_fd;
    (void)want_write;
    (void)timeout_ms;
    return 1;
}

static int64_t kit_unix_socket(void *ctx) {
    factory_relay_kit_state *state = ctx;
    return state->unix_socket_result;
}

static int64_t kit_unix_connect(void *ctx, int sock_fd, const char *path) {
    factory_relay_kit_state *state = ctx;
    (void)sock_fd;
    kit_trace(state, 'U');
    size_t length = strlen(path);
    if (length >= sizeof state->unix_connect_path) {
        length = sizeof state->unix_connect_path - 1u;
    }
    memcpy(state->unix_connect_path, path, length);
    state->unix_connect_path[length] = '\0';
    return state->unix_connect_result;
}

static int64_t kit_unix_recv(void *ctx, int sock_fd, void *buf, size_t cap) {
    factory_relay_kit_state *state = ctx;
    (void)sock_fd;
    return kit_recv_from(&state->unix_end, &state->client_end, buf, cap);
}

static int64_t kit_unix_send(void *ctx, int sock_fd, const void *buf, size_t len) {
    factory_relay_kit_state *state = ctx;
    (void)sock_fd;
    return kit_send_into(&state->unix_end, buf, len);
}

static int64_t kit_unix_close(void *ctx, int sock_fd) {
    factory_relay_kit_state *state = ctx;
    kit_record_close(state, (int32_t)sock_fd);
    return 0;
}

static int64_t kit_unix_stub_bind(void *ctx, int sock_fd, const char *path) {
    (void)ctx;
    (void)sock_fd;
    (void)path;
    return 0;
}

static int64_t kit_unix_stub_path(void *ctx, const char *path) {
    (void)ctx;
    (void)path;
    return 0;
}

static int64_t kit_unix_stub_mode(void *ctx, const char *path, uint32_t mode) {
    (void)ctx;
    (void)path;
    (void)mode;
    return 0;
}

static int64_t kit_unix_stub_two(void *ctx, const char *first, const char *second) {
    (void)ctx;
    (void)first;
    (void)second;
    return 0;
}

static int64_t kit_unix_stub_backlog(void *ctx, int sock_fd, int backlog) {
    (void)ctx;
    (void)sock_fd;
    (void)backlog;
    return 0;
}

static int64_t kit_unix_stub_accept(void *ctx, int sock_fd) {
    (void)ctx;
    (void)sock_fd;
    return -(int64_t)EAGAIN;
}

static int64_t kit_pair_nonblock(void *ctx, int32_t sock_fd) {
    (void)ctx;
    (void)sock_fd;
    return 0;
}

static int64_t kit_pair_finish(void *ctx, int32_t sock_fd) {
    factory_relay_kit_state *state = ctx;
    kit_end_for(state, sock_fd)->finish_count++;
    return 0;
}

static int64_t kit_pair_wait(void *ctx, pnet_pair_wait_t *both, int32_t timeout_ms) {
    factory_relay_kit_state *state = ctx;
    state->last_wait_timeout = timeout_ms;
    both->ready[0] = 0u;
    both->ready[1] = 0u;
    if (state->wait_eintr > 0u) {
        state->wait_eintr--;
        return -(int64_t)EINTR;
    }
    if (state->wait_zero > 0u) {
        state->wait_zero--;
        return 0;
    }
    if (state->wait_error < 0) {
        return state->wait_error;
    }
    both->ready[0] = both->want[0];
    both->ready[1] = both->want[1];
    return (both->ready[0] != 0u ? 1 : 0) + (both->ready[1] != 0u ? 1 : 0);
}

static int64_t kit_proc_fork(void *ctx) {
    factory_relay_kit_state *state = ctx;
    kit_trace(state, 'F');
    state->fork_calls++;
    if (state->fork_calls == 1u) {
        return state->daemon_fork_result;
    }
    state->conn_fork_calls++;
    if (state->conn_fork_pos >= state->conn_fork_count) {
        return -(int64_t)EAGAIN;
    }
    int64_t result = state->conn_fork_results[state->conn_fork_pos];
    state->conn_fork_pos++;
    return result;
}

static int64_t kit_proc_exit(void *ctx, int32_t code) {
    factory_relay_kit_state *state = ctx;
    kit_trace(state, 'E');
    if (state->exit_count < FACTORY_RELAY_KIT_SLOTS) {
        state->exits[state->exit_count] = code;
        state->exit_count++;
    }
    return 0;
}

static int64_t kit_proc_close(void *ctx, int64_t desc) {
    factory_relay_kit_state *state = ctx;
    kit_record_close(state, (int32_t)(desc & INT32_MAX));
    return 0;
}

static int64_t kit_proc_write(void *ctx, int32_t desc, const void *buf, size_t len) {
    factory_relay_kit_state *state = ctx;
    if (desc == 2) {
        size_t room = sizeof state->stderr_buf - 1u - state->stderr_len;
        size_t take = len < room ? len : room;
        memcpy(state->stderr_buf + state->stderr_len, buf, take);
        state->stderr_len += take;
        state->stderr_buf[state->stderr_len] = '\0';
    }
    return (int64_t)len;
}

static int64_t kit_proc_open(void *ctx, const char *path, int32_t flags, int32_t mode) {
    factory_relay_kit_state *state = ctx;
    (void)mode;
    kit_trace(state, 'O');
    state->open_calls++;
    state->open_flags = flags;
    size_t length = strlen(path);
    if (length >= sizeof state->open_path) {
        length = sizeof state->open_path - 1u;
    }
    memcpy(state->open_path, path, length);
    state->open_path[length] = '\0';
    return state->devnull_fd;
}

static int64_t kit_proc_dup2(void *ctx, int64_t old_fd, int64_t new_fd) {
    factory_relay_kit_state *state = ctx;
    (void)old_fd;
    kit_trace(state, 'D');
    if (state->dup2_count < 8u) {
        state->dup2_targets[state->dup2_count] = new_fd;
        state->dup2_count++;
    }
    return 0;
}

static int64_t kit_proc_setpgid(void *ctx, int64_t pid, int64_t pgid) {
    factory_relay_kit_state *state = ctx;
    kit_trace(state, 'G');
    state->setpgid_calls++;
    state->setpgid_pid = pid;
    state->setpgid_pgid = pgid;
    return 0;
}

static int64_t kit_proc_wait4(void *ctx, int64_t pid, int32_t opts, pproc_wait_t *out) {
    factory_relay_kit_state *state = ctx;
    (void)out;
    kit_trace(state, 'W');
    state->wait4_calls++;
    state->last_wait4_pid = pid;
    state->last_wait4_opts = opts;
    if (state->wait4_pos >= state->wait4_count) {
        return 0;
    }
    int64_t result = state->wait4_results[state->wait4_pos];
    state->wait4_pos++;
    return result;
}

static const plis_sys_t kit_listen_table = {
    kit_listen_socket,
    kit_listen_reuse,
    kit_listen_bind,
    kit_listen_listen,
    kit_listen_getsockname,
    kit_listen_accept,
    kit_listen_recv,
    kit_listen_send,
    kit_listen_close,
    kit_listen_wait,
    kit_listen_wait_fd
};

static const punix_sys_t kit_unix_table = {
    kit_unix_socket,
    kit_unix_stub_bind,
    kit_unix_stub_backlog,
    kit_unix_connect,
    kit_unix_stub_path,
    kit_unix_stub_path,
    kit_unix_stub_mode,
    kit_unix_stub_two,
    kit_unix_stub_two,
    kit_unix_stub_path,
    kit_unix_stub_path,
    kit_unix_stub_accept,
    kit_unix_recv,
    kit_unix_send,
    kit_unix_close,
    kit_listen_wait,
    kit_listen_wait_fd
};

static const pnet_pair_sys_t kit_pair_table = {
    kit_pair_nonblock,
    kit_pair_finish,
    kit_pair_wait
};

static const pproc_sys_t kit_proc_table = {
    NULL,
    NULL,
    NULL,
    kit_proc_fork,
    NULL,
    kit_proc_exit,
    kit_proc_close,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    kit_proc_write,
    kit_proc_open,
    kit_proc_dup2,
    NULL,
    kit_proc_setpgid,
    NULL,
    NULL,
    NULL,
    NULL,
    kit_proc_wait4,
    NULL,
    NULL
};

factory_relay_kit_state *factory_relay_kit_reset(void) {
    memset(&kit_storage, 0, sizeof kit_storage);
    kit_storage.world.listen = &kit_listen_table;
    kit_storage.world.unix_net = &kit_unix_table;
    kit_storage.world.pair = &kit_pair_table;
    kit_storage.world.proc = &kit_proc_table;
    kit_storage.world.ctx = &kit_storage;
    kit_storage.listen_fd = 3;
    kit_storage.socket_result = 3;
    kit_storage.unix_fd = 9;
    kit_storage.unix_socket_result = 9;
    kit_storage.devnull_fd = 4;
    kit_storage.daemon_fork_result = 200;
    kit_storage.listen_wait_limit = 0u;
    kit_storage.listen_wait_error = -(int64_t)ECANCELED;
    return &kit_storage;
}

bool factory_relay_kit_closed_fd(const factory_relay_kit_state *state, int32_t target_fd) {
    for (size_t index = 0u; index < state->closed_count; index++) {
        if (state->closed_fds[index] == target_fd) {
            return true;
        }
    }
    return false;
}

void factory_relay_kit_fill(factory_relay_kit_end *end, const unsigned char *data, size_t length) {
    if (length > FACTORY_RELAY_KIT_DATA) {
        length = FACTORY_RELAY_KIT_DATA;
    }
    memcpy(end->input, data, length);
    end->input_len = length;
    end->input_pos = 0u;
}
