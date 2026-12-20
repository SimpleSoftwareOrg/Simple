#include <errno.h>
#include <string.h>

#include "lib/io/qmp/tests/kit.h"

void qmp_kit_init(qmp_kit *kit) {
    memset(kit, 0, sizeof *kit);
    kit->next_fd = 7;
    kit->socket_ret = 0;
    kit->connect_ret = 0;
    kit->poll_ret = 1;
    kit->so_error_ret = 0;
}

void qmp_kit_push_rx(qmp_kit *kit, const char *text) {
    size_t len = strlen(text);
    size_t avail = QMP_KIT_RX_CAP - kit->rx_len;
    if (len > avail) {
        len = avail;
    }
    memcpy(kit->rx_data + kit->rx_len, text, len);
    kit->rx_len += len;
}

static int32_t kit_socket(void *context) {
    qmp_kit *kit = context;
    kit->socket_calls++;
    if (kit->socket_ret < 0) {
        return kit->socket_ret;
    }
    return kit->next_fd;
}

static int64_t kit_connect(void *context, int32_t descriptor, const char *socket_path) {
    qmp_kit *kit = context;
    (void)descriptor;
    kit->connect_calls++;
    size_t len = strlen(socket_path);
    if (len >= sizeof kit->last_path) {
        len = sizeof kit->last_path - 1u;
    }
    memcpy(kit->last_path, socket_path, len);
    kit->last_path[len] = '\0';
    return kit->connect_ret;
}

static int64_t kit_poll_out(void *context, int32_t descriptor) {
    qmp_kit *kit = context;
    (void)descriptor;
    kit->poll_calls++;
    return kit->poll_ret;
}

static int64_t kit_so_error(void *context, int32_t descriptor) {
    qmp_kit *kit = context;
    (void)descriptor;
    kit->so_error_calls++;
    return kit->so_error_ret;
}

static int64_t kit_send(void *context, int32_t descriptor, const void *buf, size_t len) {
    qmp_kit *kit = context;
    (void)descriptor;
    kit->send_calls++;
    if (kit->send_ret < 0) {
        return kit->send_ret;
    }
    size_t take = (kit->send_chunk > 0u && kit->send_chunk < len) ? kit->send_chunk : len;
    if (kit->tx_len + take > QMP_KIT_TX_CAP) {
        return -(int64_t)EAGAIN;
    }
    memcpy(kit->tx_data + kit->tx_len, buf, take);
    kit->tx_len += take;
    return (int64_t)take;
}

static int64_t kit_recv(void *context, int32_t descriptor, void *buf, size_t cap) {
    qmp_kit *kit = context;
    (void)descriptor;
    kit->recv_calls++;
    if (kit->recv_err < 0) {
        return kit->recv_err;
    }
    size_t avail = kit->rx_len - kit->rx_pos;
    if (avail == 0u) {
        return kit->recv_eof ? 0 : -(int64_t)EAGAIN;
    }
    size_t take = avail < cap ? avail : cap;
    if (kit->recv_chunk > 0u && kit->recv_chunk < take) {
        take = kit->recv_chunk;
    }
    memcpy(buf, kit->rx_data + kit->rx_pos, take);
    kit->rx_pos += take;
    return (int64_t)take;
}

static int64_t kit_close(void *context, int32_t descriptor) {
    qmp_kit *kit = context;
    (void)descriptor;
    kit->close_calls++;
    return 0;
}

const qmp_sys qmp_kit_sys = {
    kit_socket, kit_connect, kit_poll_out, kit_so_error, kit_send, kit_recv, kit_close};
