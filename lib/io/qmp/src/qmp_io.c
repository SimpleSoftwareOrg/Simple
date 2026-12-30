#include <errno.h>
#include <string.h>

#include "lib/io/qmp/qmp_io.h"

typedef struct qmp_line_out {
    char *buf;
    size_t cap;
    size_t *len;
} qmp_line_out;

static bool sys_complete(const qmp_sys *sys) {
    return sys->socket != NULL && sys->connect != NULL && sys->poll_out != NULL &&
           sys->so_error != NULL && sys->send != NULL && sys->recv != NULL && sys->close != NULL;
}

bool qmp_io_init(qmp_io *client, const qmp_io_config *config) {
    if (client == NULL || config == NULL || config->sys == NULL || !sys_complete(config->sys) ||
        config->rx_buf == NULL || config->rx_cap == 0u) {
        return false;
    }
    client->sys = config->sys;
    client->sys_ctx = config->sys_ctx;
    client->rx_buf = config->rx_buf;
    client->rx_cap = config->rx_cap;
    client->rx_len = 0u;
    client->descriptor = -1;
    client->state = QMP_STATE_CLOSED;
    client->rx_discarding = false;
    return true;
}

bool qmp_io_init_real(qmp_io *client, char *rx_buf, size_t rx_cap) {
    qmp_io_config config = {&qmp_sys_libc, NULL, rx_buf, rx_cap};
    return qmp_io_init(client, &config);
}

bool qmp_io_is_open(const qmp_io *client) {
    return client != NULL && client->state == QMP_STATE_OPEN;
}

int32_t qmp_io_fd(const qmp_io *client) {
    if (client == NULL || client->state == QMP_STATE_CLOSED) {
        return -1;
    }
    return client->descriptor;
}

static qmp_io_rc map_errno(int64_t code) {
    if (code == -(int64_t)EAGAIN || code == -(int64_t)EINTR) {
        return QMP_IO_AGAIN;
    }
    return QMP_IO_NET;
}

static bool copy_socket_path(core_str_t path, char *dest) {
    if (path.ptr == NULL || path.len == 0u || path.len > QMP_SOCKET_PATH_MAX) {
        return false;
    }
    for (size_t idx = 0u; idx < path.len; idx++) {
        if (path.ptr[idx] == '\0') {
            return false;
        }
        dest[idx] = path.ptr[idx];
    }
    dest[path.len] = '\0';
    return true;
}

static void reset_rx(qmp_io *client) {
    client->rx_len = 0u;
    client->rx_discarding = false;
}

static void drop_descriptor(qmp_io *client) {
    (void)client->sys->close(client->sys_ctx, client->descriptor);
    client->descriptor = -1;
    client->state = QMP_STATE_CLOSED;
    reset_rx(client);
}

static qmp_io_rc finish_connect(qmp_io *client) {
    int64_t ready = client->sys->poll_out(client->sys_ctx, client->descriptor);
    if (ready == 0 || ready == -(int64_t)EAGAIN || ready == -(int64_t)EINTR) {
        return QMP_IO_AGAIN;
    }
    if (ready < 0) {
        drop_descriptor(client);
        return QMP_IO_NET;
    }
    int64_t err = client->sys->so_error(client->sys_ctx, client->descriptor);
    if (err == 0) {
        client->state = QMP_STATE_OPEN;
        return QMP_IO_OK;
    }
    drop_descriptor(client);
    return QMP_IO_NET;
}

static qmp_io_rc set_connected(qmp_io *client, int32_t desc, qmp_io_state state, qmp_io_rc result) {
    client->descriptor = desc;
    client->state = state;
    reset_rx(client);
    return result;
}

static qmp_io_rc start_connect(qmp_io *client, const char *path_copy) {
    int32_t sock_fd = client->sys->socket(client->sys_ctx);
    if (sock_fd < 0) {
        return map_errno(sock_fd);
    }
    int64_t status = client->sys->connect(client->sys_ctx, sock_fd, path_copy);
    if (status == 0) {
        return set_connected(client, sock_fd, QMP_STATE_OPEN, QMP_IO_OK);
    }
    if (status == -(int64_t)EINPROGRESS) {
        return set_connected(client, sock_fd, QMP_STATE_CONNECTING, QMP_IO_AGAIN);
    }
    (void)client->sys->close(client->sys_ctx, sock_fd);
    return map_errno(status);
}

qmp_io_rc qmp_io_connect(qmp_io *client, core_str_t socket_path) {
    char path_copy[QMP_SOCKET_PATH_MAX + 1u];
    if (client == NULL || !copy_socket_path(socket_path, path_copy)) {
        return QMP_IO_ARG;
    }
    if (client->state == QMP_STATE_OPEN) {
        return QMP_IO_OPEN;
    }
    if (client->state == QMP_STATE_CONNECTING) {
        return finish_connect(client);
    }
    return start_connect(client, path_copy);
}

qmp_io_rc qmp_io_send(qmp_io *client, const void *buf, size_t len, size_t *sent) {
    if (client == NULL || buf == NULL || sent == NULL || len == 0u) {
        return QMP_IO_ARG;
    }
    if (client->state != QMP_STATE_OPEN) {
        return QMP_IO_CLOSED;
    }
    int64_t wrote = client->sys->send(client->sys_ctx, client->descriptor, buf, len);
    if (wrote < 0) {
        return map_errno(wrote);
    }
    if (wrote == 0) {
        return QMP_IO_AGAIN;
    }
    *sent = (size_t)wrote;
    return QMP_IO_OK;
}

static size_t find_newline(const char *buf, size_t len) {
    for (size_t idx = 0u; idx < len; idx++) {
        if (buf[idx] == '\n') {
            return idx;
        }
    }
    return len;
}

static void consume_prefix(qmp_io *client, size_t count) {
    size_t remain = client->rx_len - count;
    if (remain > 0u) {
        memmove(client->rx_buf, client->rx_buf + count, remain);
    }
    client->rx_len = remain;
}

static qmp_io_rc extract_line(qmp_io *client, size_t nl_pos, qmp_line_out target) {
    size_t line_len = nl_pos;
    if (line_len > 0u && client->rx_buf[line_len - 1u] == '\r') {
        line_len--;
    }
    if (line_len > target.cap) {
        consume_prefix(client, nl_pos + 1u);
        return QMP_IO_TOO_LONG;
    }
    if (line_len > 0u) {
        memcpy(target.buf, client->rx_buf, line_len);
    }
    *target.len = line_len;
    consume_prefix(client, nl_pos + 1u);
    return QMP_IO_OK;
}

static qmp_io_rc map_recv_nonpos(qmp_io *client, int64_t got) {
    if (got == 0) {
        reset_rx(client);
        return QMP_IO_CLOSED;
    }
    qmp_io_rc status = map_errno(got);
    if (status == QMP_IO_NET) {
        reset_rx(client);
    }
    return status;
}

static qmp_io_rc discard_step(qmp_io *client) {
    int64_t got = client->sys->recv(client->sys_ctx, client->descriptor, client->rx_buf, client->rx_cap);
    if (got <= 0) {
        return map_recv_nonpos(client, got);
    }
    client->rx_len = (size_t)got;
    size_t nl_pos = find_newline(client->rx_buf, client->rx_len);
    if (nl_pos < client->rx_len) {
        consume_prefix(client, nl_pos + 1u);
        client->rx_discarding = false;
    } else {
        client->rx_len = 0u;
    }
    return QMP_IO_TOO_LONG;
}

static qmp_io_rc finish_rx(qmp_io *client, qmp_line_out target) {
    size_t nl_pos = find_newline(client->rx_buf, client->rx_len);
    if (nl_pos < client->rx_len) {
        return extract_line(client, nl_pos, target);
    }
    if (client->rx_len == client->rx_cap) {
        client->rx_len = 0u;
        client->rx_discarding = true;
        return QMP_IO_TOO_LONG;
    }
    return QMP_IO_AGAIN;
}

static qmp_io_rc read_more(qmp_io *client, qmp_line_out target) {
    size_t room = client->rx_cap - client->rx_len;
    int64_t got = client->sys->recv(client->sys_ctx, client->descriptor, client->rx_buf + client->rx_len, room);
    if (got <= 0) {
        return map_recv_nonpos(client, got);
    }
    client->rx_len += (size_t)got;
    return finish_rx(client, target);
}

qmp_io_rc qmp_io_recv_line(qmp_io *client, char *out_buf, size_t out_cap, size_t *out_len) {
    qmp_line_out target = {out_buf, out_cap, out_len};
    if (client == NULL || out_buf == NULL || out_len == NULL || out_cap == 0u) {
        return QMP_IO_ARG;
    }
    if (client->state != QMP_STATE_OPEN) {
        return QMP_IO_CLOSED;
    }
    if (client->rx_discarding) {
        return discard_step(client);
    }
    qmp_io_rc ready = finish_rx(client, target);
    if (ready != QMP_IO_AGAIN) {
        return ready;
    }
    return read_more(client, target);
}

qmp_io_rc qmp_io_close(qmp_io *client) {
    if (client == NULL) {
        return QMP_IO_ARG;
    }
    if (client->state == QMP_STATE_CLOSED) {
        return QMP_IO_CLOSED;
    }
    drop_descriptor(client);
    return QMP_IO_OK;
}

void qmp_io_drop(qmp_io *client) {
    if (client != NULL && client->state != QMP_STATE_CLOSED) drop_descriptor(client);
}

static qmp_io_rc port_connect(void *context, core_str_t socket_path) {
    qmp_io *client = context;
    return qmp_io_connect(client, socket_path);
}

static qmp_io_rc port_send(void *context, const void *buf, size_t len, size_t *sent) {
    qmp_io *client = context;
    return qmp_io_send(client, buf, len, sent);
}

static qmp_io_rc port_recv_line(void *context, char *out_buf, size_t out_cap, size_t *out_len) {
    qmp_io *client = context;
    return qmp_io_recv_line(client, out_buf, out_cap, out_len);
}

static qmp_io_rc port_close(void *context) {
    qmp_io *client = context;
    return qmp_io_close(client);
}

static const qmp_port_ops io_port_ops = {port_connect, port_send, port_recv_line, port_close};

qmp_port qmp_io_port(qmp_io *client) {
    qmp_port port = {&io_port_ops, client};
    return port;
}

qmp_io_rc qmp_port_recv_msg(qmp_port port, qmp_msg_buf work, qmp_message *out_msg) {
    size_t line_len = 0u;
    if (port.ops == NULL || port.ops->recv_line == NULL || work.line_buf == NULL ||
        work.line_cap == 0u || work.scratch == NULL || out_msg == NULL) {
        return QMP_IO_ARG;
    }
    qmp_io_rc status = port.ops->recv_line(port.context, work.line_buf, work.line_cap, &line_len);
    if (status != QMP_IO_OK) {
        return status;
    }
    if (qmp_parse_line(work.scratch, (core_str_t){work.line_buf, line_len}, out_msg) != QMP_CODEC_OK) {
        return QMP_IO_BAD_MSG;
    }
    return QMP_IO_OK;
}
