#include "lib/drv/rootswap/tests/rootswap_line_kit.h"

#include <string.h>

enum { SW_LISTENER_FD = 60, SW_FIRST_FD = 70, SW_NET_AGAIN = 11, SW_NET_BAD = 9 };

static sw_client *client_of(int32_t handle) {
    int32_t index = handle - SW_FIRST_FD;
    return handle >= SW_FIRST_FD && (uint32_t)index < sw_net_state.count ? &sw_net_state.clients[index] : NULL;
}

static int64_t net_socket(void *context) {
    (void)context;
    sw_net_state.listener_open = true;
    return SW_LISTENER_FD;
}

static int64_t net_ok(void *context, int32_t handle) {
    (void)context;
    (void)handle;
    return 0;
}

static int64_t net_bind(void *context, int32_t handle, const uint8_t address[4], uint16_t port) {
    (void)context;
    (void)handle;
    if (address[0] != 127) return -SW_NET_BAD;
    sw_net_state.bound_port = port;
    return 0;
}

static int64_t net_listen(void *context, int32_t handle, int32_t backlog) {
    (void)context;
    (void)handle;
    (void)backlog;
    sw_net_state.listens++;
    return 0;
}

static int64_t net_name(void *context, int32_t handle, uint16_t *port) {
    (void)context;
    (void)handle;
    *port = sw_net_state.bound_port;
    return 0;
}

static int64_t net_accept(void *context, int32_t handle) {
    uint32_t index = sw_net_state.next_accept;
    (void)context;
    if (handle != SW_LISTENER_FD || index >= sw_net_state.count) return -SW_NET_AGAIN;
    sw_net_state.next_accept++;
    return SW_FIRST_FD + (int32_t)index;
}

static int64_t net_recv(void *context, int32_t handle, void *buffer, size_t capacity) {
    sw_client *client = client_of(handle);
    size_t left;
    size_t give;
    (void)context;
    if (client == NULL || client->closed) return -SW_NET_BAD;
    left = client->input_len - client->taken;
    if (left == 0) return -SW_NET_AGAIN;
    give = left < capacity ? left : capacity;
    memcpy(buffer, client->input + client->taken, give);
    client->taken += give;
    return (int64_t)give;
}

static int64_t net_send(void *context, int32_t handle, const void *buffer, size_t len) {
    sw_client *client = client_of(handle);
    size_t room;
    size_t give;
    (void)context;
    if (client == NULL || client->closed) return -SW_NET_BAD;
    room = sizeof client->output - client->output_len;
    if (room == 0) return -SW_NET_AGAIN;
    give = len < room ? len : room;
    memcpy(client->output + client->output_len, buffer, give);
    client->output_len += give;
    return (int64_t)give;
}

static int64_t net_close(void *context, int32_t handle) {
    sw_client *client = client_of(handle);
    (void)context;
    if (handle == SW_LISTENER_FD) {
        sw_net_state.listener_open = false;
        return 0;
    }
    if (client == NULL) return -SW_NET_BAD;
    if (!client->closed) sw_net_state.closes++;
    client->closed = true;
    return 0;
}

static int64_t net_wait(void *context, const int32_t *handles, size_t count, uint32_t timeout_ms) {
    (void)context;
    (void)handles;
    (void)count;
    (void)timeout_ms;
    return 0;
}

static int64_t net_wait_one(void *context, int32_t handle, bool write, uint32_t timeout_ms) {
    (void)context;
    (void)handle;
    (void)write;
    (void)timeout_ms;
    return 0;
}

const plis_sys_t *sw_line_net_table(void) {
    static const plis_sys_t table = {net_socket, net_ok, net_bind, net_listen, net_name, net_accept,
                                     net_recv, net_send, net_close, net_wait, net_wait_one};
    return &table;
}
