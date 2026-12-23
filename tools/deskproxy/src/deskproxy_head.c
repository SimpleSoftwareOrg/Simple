#include <errno.h>

#include "tools/deskproxy/src/deskproxy_internal.h"

static const core_str_t head_end = {"\r\n\r\n", 4u};

static bool deskproxy_head_complete(deskproxy_work *work) {
    size_t found = core_str_find((core_str_t){work->head, work->head_used}, head_end);
    if (found == CORE_NPOS) {
        return false;
    }
    work->head_length = found + head_end.len;
    return true;
}

static bool deskproxy_head_wait(const deskproxy_work *work, uint64_t limit) {
    const deskproxy_world *world = &work->world;
    uint64_t now = world->net->now_ms(world->ctx);
    if (now >= limit) {
        return false;
    }
    int64_t ready = world->net->poll(world->ctx, work->guest, PNET_POLL_IN, (int64_t)(limit - now));
    return ready > 0 || ready == -EINTR;
}

static int64_t deskproxy_head_read(deskproxy_work *work) {
    const deskproxy_world *world = &work->world;
    size_t room = sizeof work->head - work->head_used;
    int64_t got = world->net->recv(world->ctx, work->guest, work->head + work->head_used, room);
    if (got > 0) {
        work->head_used += (size_t)got;
    }
    return got;
}

static deskproxy_verdict deskproxy_head_ended(const deskproxy_work *work, deskproxy_verdict begun) {
    return work->head_used == 0u ? DESKPROXY_NO_REQUEST : begun;
}

deskproxy_verdict deskproxy_head_receive(deskproxy_work *work) {
    const deskproxy_world *world = &work->world;
    uint64_t limit = world->net->now_ms(world->ctx) + DESKPROXY_HEAD_MS;
    while (work->head_used < sizeof work->head) {
        if (!deskproxy_head_wait(work, limit)) {
            return deskproxy_head_ended(work, DESKPROXY_SLOW_HEAD);
        }
        int64_t got = deskproxy_head_read(work);
        if (got <= 0 && got != -EAGAIN && got != -EINTR) {
            return deskproxy_head_ended(work, DESKPROXY_BAD_REQUEST);
        }
        if (got > 0 && deskproxy_head_complete(work)) {
            return DESKPROXY_ALLOWED;
        }
    }
    return DESKPROXY_LONG_HEAD;
}
