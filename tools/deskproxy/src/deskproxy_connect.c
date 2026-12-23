#include <errno.h>

#include "tools/deskproxy/src/deskproxy_internal.h"

static bool deskproxy_connect_done(const deskproxy_world *world, int32_t sock) {
    uint64_t now = world->net->now_ms(world->ctx);
    uint64_t limit = now + DESKPROXY_ADDRESS_MS;
    int64_t ready = -EINTR;
    while (ready == -EINTR && now < limit) {
        ready = world->net->poll(world->ctx, sock, PNET_POLL_OUT, (int64_t)(limit - now));
        now = world->net->now_ms(world->ctx);
    }
    return ready > 0 && world->net->so_error(world->ctx, sock) == 0;
}

bool deskproxy_connect(const deskproxy_world *world, const deskproxy_place *place, int32_t *out) {
    int64_t opened = world->net->socket(world->ctx, place->address->family);
    if (opened < 0 || opened > INT32_MAX) {
        return false;
    }
    int32_t sock = (int32_t)opened;
    int64_t result = world->net->connect(world->ctx, sock, place->address, place->port);
    bool waiting = result == -EINPROGRESS || result == -EINTR;
    if (result == 0 || (waiting && deskproxy_connect_done(world, sock))) {
        *out = sock;
        return true;
    }
    (void)world->net->close(world->ctx, sock);
    return false;
}

bool deskproxy_resolve(void *ctx, const char *name, deskproxy_found *out) {
    (void)ctx;
    out->count = 0u;
    return pnet_resolve_v4(name, out->rows, PNET_ADDR_MAX, &out->count) == 0 && out->count > 0u;
}
