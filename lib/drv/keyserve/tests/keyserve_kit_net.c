#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/keyserve/tests/keyserve_kit.h"

enum { NET_AGAIN = 11, NET_BAD = 9, NET_PIPE = 32, BOUND_PORT = 18438, LISTENER_FD = 3, FIRST_FD = 10 };

keyserve_kit_client keyserve_kit_clients[KEYSERVE_KIT_CLIENTS];
static int32_t client_count;
static int32_t next_client;

static keyserve_kit_client *keyserve_kit_client_of(int32_t handle) {
    int32_t index = handle - FIRST_FD;
    return handle >= FIRST_FD && index < client_count ? &keyserve_kit_clients[index] : NULL;
}

static int64_t keyserve_kit_socket(void *context) {
    (void)context;
    return LISTENER_FD;
}

static int64_t keyserve_kit_fine(void *context, int32_t handle) {
    (void)context;
    (void)handle;
    return 0;
}

static int64_t keyserve_kit_bind(void *context, int32_t handle, const uint8_t address[4], uint16_t port) {
    (void)context;
    (void)handle;
    (void)port;
    return address[0] == 127 ? 0 : -NET_BAD;
}

static int64_t keyserve_kit_listen(void *context, int32_t handle, int32_t backlog) {
    (void)backlog;
    return keyserve_kit_fine(context, handle);
}

static int64_t keyserve_kit_name(void *context, int32_t handle, uint16_t *port) {
    *port = BOUND_PORT;
    return keyserve_kit_fine(context, handle);
}

static int64_t keyserve_kit_accept(void *context, int32_t handle) {
    int32_t index = next_client;
    (void)context;
    (void)handle;
    if (index >= client_count) return -NET_AGAIN;
    next_client++;
    keyserve_kit_clients[index].accepted = true;
    return FIRST_FD + (int64_t)index;
}

static int64_t keyserve_kit_recv(void *context, int32_t handle, void *buffer, size_t capacity) {
    keyserve_kit_client *client = keyserve_kit_client_of(handle);
    size_t give;
    (void)context;
    if (client == NULL || client->closed) return -NET_BAD;
    give = client->given_len - client->taken;
    if (give == 0) return client->gone ? 0 : -NET_AGAIN;
    give = give < capacity ? give : capacity;
    memcpy(buffer, client->given + client->taken, give);
    client->taken += give;
    return (int64_t)give;
}

static int64_t keyserve_kit_take_answer(void *context, int32_t handle, const void *buffer, size_t len) {
    keyserve_kit_client *client = keyserve_kit_client_of(handle);
    size_t room;
    (void)context;
    if (client == NULL || client->closed) return -NET_BAD;
    if (client->gone) return -NET_PIPE;
    room = client->window - client->out_len;
    if (room == 0) return -NET_AGAIN;
    room = len < room ? len : room;
    memcpy(client->output + client->out_len, buffer, room);
    client->out_len += room;
    return (int64_t)room;
}

static int64_t keyserve_kit_hang_up(void *context, int32_t handle) {
    keyserve_kit_client *client = keyserve_kit_client_of(handle);
    (void)context;
    if (client == NULL) return -NET_BAD;
    client->closed = true;
    return 0;
}

static int64_t keyserve_kit_wait_many(void *context, const int32_t *handles, size_t count, uint32_t timeout_ms) {
    (void)context;
    (void)handles;
    (void)count;
    (void)timeout_ms;
    return 0;
}

static int64_t keyserve_kit_wait_one(void *context, int32_t handle, bool writing, uint32_t timeout_ms) {
    (void)writing;
    (void)timeout_ms;
    return keyserve_kit_fine(context, handle);
}

const plis_sys_t *keyserve_kit_net(void) {
    static const plis_sys_t table = {keyserve_kit_socket, keyserve_kit_fine, keyserve_kit_bind, keyserve_kit_listen,
                                     keyserve_kit_name, keyserve_kit_accept, keyserve_kit_recv, keyserve_kit_take_answer,
                                     keyserve_kit_hang_up, keyserve_kit_wait_many, keyserve_kit_wait_one};
    return &table;
}

void keyserve_kit_net_reset(void) {
    for (int32_t index = 0; index < client_count; index++) {
        memset(&keyserve_kit_clients[index], 0, sizeof keyserve_kit_clients[index]);
    }
    client_count = 0;
    next_client = 0;
}

bool keyserve_kit_feed(keyserve_kit_client *client, const void *bytes, size_t len) {
    if (client == NULL || len > sizeof client->given - client->given_len) return false;
    if (len > 0) memcpy(client->given + client->given_len, bytes, len);
    client->given_len += len;
    return true;
}

keyserve_kit_client *keyserve_kit_connect(const void *bytes, size_t len) {
    keyserve_kit_client *client;
    if (client_count >= KEYSERVE_KIT_CLIENTS) return NULL;
    client = &keyserve_kit_clients[client_count];
    client_count++;
    client->window = sizeof client->output;
    return keyserve_kit_feed(client, bytes, len) ? client : NULL;
}
