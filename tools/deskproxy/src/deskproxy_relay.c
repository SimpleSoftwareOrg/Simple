#include <errno.h>

#include "tools/deskproxy/src/deskproxy_internal.h"

typedef struct deskproxy_path {
    deskproxy_flow *flow;
    size_t from;
    size_t into;
} deskproxy_path;

static bool deskproxy_again(int64_t result) { return result == -EAGAIN || result == -EINTR; }

static void deskproxy_finish(const deskproxy_world *world, deskproxy_flow *flow, int32_t into) {
    flow->finished = true;
    (void)world->pair->finish_sending(world->ctx, into);
}

static bool deskproxy_fill(const deskproxy_world *world, deskproxy_flow *flow, const int32_t sock[2]) {
    int64_t got = world->net->recv(world->ctx, sock[0], flow->bytes, sizeof flow->bytes);
    if (deskproxy_again(got)) {
        return false;
    }
    if (got <= 0) {
        deskproxy_finish(world, flow, sock[1]);
        return true;
    }
    flow->start = 0u;
    flow->end = (size_t)got;
    return true;
}

static bool deskproxy_empty(const deskproxy_world *world, deskproxy_flow *flow, const int32_t sock[2]) {
    int64_t put = world->net->send(world->ctx, sock[1], flow->bytes + flow->start, flow->end - flow->start);
    if (deskproxy_again(put)) {
        return false;
    }
    if (put < 0) {
        deskproxy_finish(world, flow, sock[1]);
        return true;
    }
    flow->start += (size_t)put;
    return put > 0;
}

static void deskproxy_want(const deskproxy_path *path, pnet_pair_wait_t *both) {
    if (path->flow->finished) {
        return;
    }
    if (path->flow->start < path->flow->end) {
        both->want[path->into] |= PNET_POLL_OUT;
    } else {
        both->want[path->from] |= PNET_POLL_IN;
    }
}

static bool deskproxy_move(const deskproxy_world *world, const deskproxy_path *path, const pnet_pair_wait_t *both) {
    const int32_t sock[2] = {both->sock[path->from], both->sock[path->into]};
    if (path->flow->finished) {
        return false;
    }
    if (path->flow->start < path->flow->end) {
        return (both->ready[path->into] & PNET_POLL_OUT) != 0u && deskproxy_empty(world, path->flow, sock);
    }
    return (both->ready[path->from] & PNET_POLL_IN) != 0u && deskproxy_fill(world, path->flow, sock);
}

static int64_t deskproxy_wait_both(const deskproxy_work *work, pnet_pair_wait_t *both, uint64_t moved_at) {
    const deskproxy_world *world = &work->world;
    bool answer_waits = work->downward.start < work->downward.end;
    uint64_t quiet = work->upward.finished && !answer_waits ? DESKPROXY_ENDED_MS : DESKPROXY_IDLE_MS;
    uint64_t passed = world->net->now_ms(world->ctx) - moved_at;
    if (work->upward.finished) {
        both->want[0] |= PNET_PAIR_GONE;
    }
    return passed >= quiet ? 0 : world->pair->wait(world->ctx, both, (int32_t)(quiet - passed));
}

void deskproxy_relay(deskproxy_work *work) {
    const deskproxy_world *world = &work->world;
    const deskproxy_path up_path = {&work->upward, 0u, 1u};
    const deskproxy_path down_path = {&work->downward, 1u, 0u};
    uint64_t moved_at = world->net->now_ms(world->ctx);
    while (!work->upward.finished || !work->downward.finished) {
        pnet_pair_wait_t both = {{work->guest, work->outside}, {0u, 0u}, {0u, 0u}};
        deskproxy_want(&up_path, &both);
        deskproxy_want(&down_path, &both);
        int64_t ready = deskproxy_wait_both(work, &both, moved_at);
        if (ready == 0 || (ready < 0 && ready != -EINTR) || (both.ready[0] & PNET_PAIR_GONE) != 0u) {
            return;
        }
        bool moved_up = deskproxy_move(world, &up_path, &both);
        bool moved_down = deskproxy_move(world, &down_path, &both);
        if (moved_up || moved_down) {
            moved_at = world->net->now_ms(world->ctx);
        }
    }
}
