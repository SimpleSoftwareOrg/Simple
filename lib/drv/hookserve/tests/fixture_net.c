#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/hookserve/tests/fixture.h"

enum { NET_AGAIN = 11, NET_BAD = 9, NET_PIPE = 32, BOUND_PORT = 18091, LISTENER_FD = 3, FIRST_FD = 10 };

static fixture_client_t fixture_clients[FIXTURE_CLIENTS];
static int32_t fixture_client_count;
static int32_t fixture_next_client;
static bool fixture_overlong;

static fixture_client_t *fixture_client_of(int32_t handle) {
    int32_t index = handle - FIRST_FD;
    return handle >= FIRST_FD && index < fixture_client_count ? &fixture_clients[index] : NULL;
}

static int64_t net_socket(void *context) {
    (void)context;
    return LISTENER_FD;
}

static int64_t net_fine(void *context, int32_t handle) {
    (void)context;
    (void)handle;
    return 0;
}

static int64_t net_bind(void *context, int32_t handle, const uint8_t address[4], uint16_t port) {
    (void)context;
    (void)handle;
    (void)port;
    return address[0] == 127 ? 0 : -NET_BAD;
}

static int64_t net_listen(void *context, int32_t handle, int32_t backlog) {
    (void)backlog;
    return net_fine(context, handle);
}

static int64_t net_name(void *context, int32_t handle, uint16_t *port) {
    *port = BOUND_PORT;
    return net_fine(context, handle);
}

static int64_t net_accept(void *context, int32_t handle) {
    (void)context;
    (void)handle;
    if (fixture_next_client >= fixture_client_count) return -NET_AGAIN;
    fixture_clients[fixture_next_client].accepted = true;
    return FIRST_FD + (int64_t)fixture_next_client++;
}

static int64_t net_more(fixture_client_t *client, void *buffer, size_t capacity) {
    size_t give = client->more_len < capacity ? client->more_len : capacity;
    if (give == 0) return client->gone ? 0 : -NET_AGAIN;
    memcpy(buffer, client->more, give);
    client->more += give;
    client->more_len -= give;
    return (int64_t)give;
}

static int64_t net_recv(void *context, int32_t handle, void *buffer, size_t capacity) {
    fixture_client_t *client = fixture_client_of(handle);
    size_t give;
    (void)context;
    if (client == NULL || client->closed) return -NET_BAD;
    if (client->taken == client->given_len) return net_more(client, buffer, capacity);
    give = client->given_len - client->taken;
    give = give < capacity ? give : capacity;
    memcpy(buffer, client->given + client->taken, give);
    client->taken += give;
    return (int64_t)give;
}

static int64_t net_send(void *context, int32_t handle, const void *buffer, size_t length) {
    fixture_client_t *client = fixture_client_of(handle);
    size_t room;
    (void)context;
    if (client == NULL || client->closed) return -NET_BAD;
    if (client->gone) return -NET_PIPE;
    room = client->window - client->out_len;
    if (length > room) fixture_overlong = true;
    if (room == 0) return -NET_AGAIN;
    length = length < room ? length : room;
    memcpy(client->output + client->out_len, buffer, length);
    client->out_len += length;
    return (int64_t)length;
}

static int64_t net_close(void *context, int32_t handle) {
    fixture_client_t *client = fixture_client_of(handle);
    (void)context;
    if (client == NULL) return -NET_BAD;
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

static int64_t net_wait_one(void *context, int32_t handle, bool writing, uint32_t timeout_ms) {
    (void)writing;
    (void)timeout_ms;
    return net_fine(context, handle);
}

const plis_sys_t *hookserve_test_net(void) {
    static const plis_sys_t table = {net_socket, net_fine, net_bind, net_listen, net_name, net_accept,
                                     net_recv, net_send, net_close, net_wait, net_wait_one};
    return &table;
}

void hookserve_test_net_reset(void) {
    memset(fixture_clients, 0, sizeof fixture_clients);
    fixture_client_count = 0;
    fixture_next_client = 0;
    fixture_overlong = false;
}

bool hookserve_test_net_overlong(void) {
    return fixture_overlong;
}

bool hookserve_test_net_feed(fixture_client_t *client, const uint8_t *bytes, size_t length) {
    if (client == NULL || client->closed || client->more_len != 0) return false;
    if (bytes == NULL && length > 0) return false;
    client->more = bytes;
    client->more_len = length;
    return true;
}

fixture_client_t *hookserve_test_connect(const uint8_t *bytes, size_t length) {
    fixture_client_t *client;
    if (fixture_client_count >= FIXTURE_CLIENTS || length > FIXTURE_HEAD_BYTES) return NULL;
    client = &fixture_clients[fixture_client_count];
    fixture_client_count++;
    if (length > 0) memcpy(client->given, bytes, length);
    client->given_len = length;
    client->window = FIXTURE_OUT_BYTES;
    return client;
}
