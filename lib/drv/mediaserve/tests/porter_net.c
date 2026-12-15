#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/mediaserve/tests/porter.h"

enum { NET_AGAIN = 11, NET_BADF = 9, NET_PIPE = 32, BOUND_PORT = 18090 };

static porter_client clients[PORTER_CLIENTS];
static unsigned char outputs[MSERVE_CONNECTIONS][PORTER_OUT_BYTES + 1];
static uint32_t client_count;
static uint32_t next_client;

static porter_client *client_of(int handle) {
    uint32_t index = (uint32_t)(handle - PORTER_FIRST_FD);
    return handle >= PORTER_FIRST_FD && index < client_count ? &clients[index] : NULL;
}

static unsigned char *output_of(const porter_client *client) {
    return outputs[(client - clients) % MSERVE_CONNECTIONS];
}

static int64_t net_socket(void *context) {
    (void)context;
    return PORTER_LISTENER_FD;
}

static int64_t net_fine(void *context, int handle) {
    (void)context;
    (void)handle;
    return 0;
}

static int64_t net_bind(void *context, int handle, const uint8_t address[4], uint16_t port) {
    (void)context;
    (void)handle;
    (void)port;
    return address[0] == 127 ? 0 : -NET_BADF;
}

static int64_t net_listen(void *context, int handle, int backlog) {
    (void)backlog;
    return net_fine(context, handle);
}

static int64_t net_name(void *context, int handle, uint16_t *port) {
    *port = BOUND_PORT;
    return net_fine(context, handle);
}

static int64_t net_accept(void *context, int handle) {
    (void)context;
    (void)handle;
    if (next_client >= client_count) return -NET_AGAIN;
    clients[next_client].accepted = true;
    return PORTER_FIRST_FD + (int64_t)next_client++;
}

static int64_t more_recv(porter_client *client, void *buffer, size_t capacity) {
    size_t give = client->more_len < capacity ? client->more_len : capacity;
    if (give == 0) return client->gone ? 0 : -NET_AGAIN;
    memcpy(buffer, client->more, give);
    client->more += give;
    client->more_len -= give;
    return (int64_t)give;
}

static int64_t net_recv(void *context, int handle, void *buffer, size_t capacity) {
    porter_client *client = client_of(handle);
    size_t give;
    (void)context;
    if (client == NULL || client->closed) return -NET_BADF;
    if (client->taken == client->given_len) return more_recv(client, buffer, capacity);
    give = client->given_len - client->taken;
    give = give < capacity ? give : capacity;
    memcpy(buffer, client->given + client->taken, give);
    client->taken += give;
    return (int64_t)give;
}

static int64_t net_send(void *context, int handle, const void *buffer, size_t len) {
    porter_client *client = client_of(handle);
    size_t room;
    (void)context;
    if (client == NULL || client->closed) return -NET_BADF;
    if (client->gone) return -NET_PIPE;
    room = client->window - client->out_len;
    if (room == 0) return -NET_AGAIN;
    len = len < room ? len : room;
    memcpy(output_of(client) + client->out_len, buffer, len);
    client->out_len += len;
    return (int64_t)len;
}

static int64_t net_close(void *context, int handle) {
    porter_client *client = client_of(handle);
    (void)context;
    if (client == NULL) return -NET_BADF;
    client->closed = true;
    return 0;
}

static int64_t net_wait(void *context, const int *handles, size_t count, uint32_t timeout_ms) {
    (void)context;
    (void)handles;
    (void)count;
    (void)timeout_ms;
    return 0;
}

static int64_t net_wait_one(void *context, int handle, bool writing, uint32_t timeout_ms) {
    (void)writing;
    (void)timeout_ms;
    return net_fine(context, handle);
}

const plis_sys_t *porter_net(void) {
    static const plis_sys_t table = {net_socket, net_fine, net_bind,  net_listen, net_name,    net_accept,
                                     net_recv,   net_send, net_close, net_wait,   net_wait_one};
    return &table;
}

void porter_net_reset(void) {
    memset(clients, 0, sizeof clients);
    client_count = 0;
    next_client = 0;
}

porter_client *porter_connect(const unsigned char *bytes, size_t len) {
    porter_client *client;
    if (client_count >= PORTER_CLIENTS || len > PORTER_HEAD_BYTES) return NULL;
    client = &clients[client_count];
    client_count++;
    memcpy(client->given, bytes, len);
    client->given_len = len;
    client->window = PORTER_OUT_BYTES;
    memset(output_of(client), 0, sizeof outputs[0]);
    return client;
}

const unsigned char *porter_out(const porter_client *client) {
    return output_of(client);
}
