#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/pageserve/tests/pageserve_kit.h"

enum { NET_AGAIN = 11, NET_BAD = 9, NET_PIPE = 32, BOUND_PORT = 18439, LISTENER_FD = 3, FIRST_FD = 10 };

pageserve_kit_client pageserve_kit_clients[PAGESERVE_KIT_CLIENTS];
int32_t pageserve_kit_backlog;
static int32_t client_count;
static int32_t next_client;

static pageserve_kit_client *pageserve_kit_client_of(int32_t handle) {
    int32_t index = handle - FIRST_FD;
    return handle >= FIRST_FD && index < client_count ? &pageserve_kit_clients[index] : NULL;
}

static int64_t pageserve_kit_socket(void *context) {
    (void)context;
    return LISTENER_FD;
}

static int64_t pageserve_kit_fine(void *context, int32_t handle) {
    (void)context;
    (void)handle;
    return 0;
}

static int64_t pageserve_kit_bind(void *context, int32_t handle, const uint8_t address[4], uint16_t port) {
    (void)context;
    (void)handle;
    (void)port;
    return address[0] == 127 ? 0 : -NET_BAD;
}

static int64_t pageserve_kit_listen(void *context, int32_t handle, int32_t backlog) {
    pageserve_kit_backlog = backlog;
    return pageserve_kit_fine(context, handle);
}

static int64_t pageserve_kit_name(void *context, int32_t handle, uint16_t *port) {
    *port = BOUND_PORT;
    return pageserve_kit_fine(context, handle);
}

static int64_t pageserve_kit_accept(void *context, int32_t handle) {
    int32_t index = next_client;
    (void)context;
    (void)handle;
    if (index >= client_count) return -NET_AGAIN;
    next_client++;
    pageserve_kit_clients[index].accepted = true;
    return FIRST_FD + (int64_t)index;
}

static int64_t pageserve_kit_recv(void *context, int32_t handle, void *buffer, size_t capacity) {
    pageserve_kit_client *client = pageserve_kit_client_of(handle);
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

static int64_t pageserve_kit_take_answer(void *context, int32_t handle, const void *buffer, size_t len) {
    pageserve_kit_client *client = pageserve_kit_client_of(handle);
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

static int64_t pageserve_kit_hang_up(void *context, int32_t handle) {
    pageserve_kit_client *client = pageserve_kit_client_of(handle);
    (void)context;
    if (client == NULL) return -NET_BAD;
    client->closed = true;
    return 0;
}

static int64_t pageserve_kit_wait_many(void *context, const int32_t *handles, size_t count, uint32_t timeout_ms) {
    (void)handles;
    (void)count;
    (void)timeout_ms;
    return pageserve_kit_fine(context, 0);
}

static int64_t pageserve_kit_wait_one(void *context, int32_t handle, bool write, uint32_t timeout_ms) {
    (void)write;
    (void)timeout_ms;
    return pageserve_kit_fine(context, handle);
}

const plis_sys_t *pageserve_kit_net(void) {
    static const plis_sys_t table = {pageserve_kit_socket, pageserve_kit_fine, pageserve_kit_bind, pageserve_kit_listen,
                                     pageserve_kit_name, pageserve_kit_accept, pageserve_kit_recv, pageserve_kit_take_answer,
                                     pageserve_kit_hang_up, pageserve_kit_wait_many, pageserve_kit_wait_one};
    return &table;
}

void pageserve_kit_net_reset(void) {
    for (int32_t index = 0; index < client_count; index++) {
        memset(&pageserve_kit_clients[index], 0, sizeof pageserve_kit_clients[index]);
    }
    client_count = 0;
    next_client = 0;
}

void pageserve_kit_net_forget(void) {
    int32_t last = client_count - 1;
    if (last < 0 || next_client != client_count || !pageserve_kit_clients[last].closed) return;
    memset(&pageserve_kit_clients[last], 0, sizeof pageserve_kit_clients[last]);
    client_count--;
    next_client--;
}

bool pageserve_kit_feed(pageserve_kit_client *client, const void *bytes, size_t len) {
    if (client == NULL || len > sizeof client->given - client->given_len) return false;
    if (len > 0) memcpy(client->given + client->given_len, bytes, len);
    client->given_len += len;
    return true;
}

pageserve_kit_client *pageserve_kit_connect(const void *bytes, size_t len) {
    pageserve_kit_client *client;
    if (client_count >= PAGESERVE_KIT_CLIENTS) return NULL;
    client = &pageserve_kit_clients[client_count];
    client_count++;
    client->window = sizeof client->output;
    return pageserve_kit_feed(client, bytes, len) ? client : NULL;
}
