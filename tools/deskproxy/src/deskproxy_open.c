#include <string.h>

#include "tools/deskproxy/src/deskproxy_internal.h"

static bool deskproxy_look_up(const deskproxy_world *world, core_str_t host, deskproxy_found *found) {
    char name[DESKPROXY_HOST_BYTES + 1];
    if (host.len > DESKPROXY_HOST_BYTES) {
        return false;
    }
    memcpy(name, host.ptr, host.len);
    name[host.len] = '\0';
    return world->resolve(world->ctx, name, found) && found->count <= PNET_ADDR_MAX;
}

static void deskproxy_keep_open(deskproxy_found *found) {
    size_t kept = 0;
    for (size_t index = 0; index < found->count; index++) {
        if (deskproxy_address_open(&found->rows[index])) {
            found->rows[kept] = found->rows[index];
            kept++;
        }
    }
    found->count = kept;
}

static deskproxy_verdict deskproxy_open_named(deskproxy_work *work, const deskproxy_request *request) {
    const deskproxy_world *world = &work->world;
    deskproxy_found found = {.count = 0u};
    if (!deskproxy_look_up(world, request->host, &found)) {
        return DESKPROXY_NO_ADDRESS;
    }
    deskproxy_keep_open(&found);
    if (found.count == 0u) {
        return DESKPROXY_CLOSED_ADDRESS;
    }
    uint64_t limit = world->net->now_ms(world->ctx) + DESKPROXY_CONNECT_MS;
    for (size_t index = 0; index < found.count && world->net->now_ms(world->ctx) < limit; index++) {
        const deskproxy_place place = {&found.rows[index], request->port};
        if (deskproxy_connect(world, &place, &work->outside)) {
            return DESKPROXY_ALLOWED;
        }
    }
    return DESKPROXY_NO_ANSWER;
}

static deskproxy_verdict deskproxy_open_test(deskproxy_work *work) {
    const deskproxy_world *world = &work->world;
    int64_t sock = world->local->socket(world->ctx);
    if (sock < 0 || sock > INT32_MAX) {
        return DESKPROXY_NO_ANSWER;
    }
    if (world->local->connect(world->ctx, (int32_t)sock, work->options.test_path) != 0) {
        (void)world->net->close(world->ctx, (int32_t)sock);
        return DESKPROXY_NO_ANSWER;
    }
    work->outside = (int32_t)sock;
    return DESKPROXY_ALLOWED;
}

deskproxy_verdict deskproxy_open(deskproxy_work *work, const deskproxy_request *request) {
    return deskproxy_is_test(&work->options, request->host) ? deskproxy_open_test(work) : deskproxy_open_named(work, request);
}
