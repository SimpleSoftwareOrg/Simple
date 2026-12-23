#include <errno.h>

#include "apps/factory/relay/factory_relay.h"

typedef enum factory_relay_step {
    FACTORY_RELAY_STEP_WAIT = 0,
    FACTORY_RELAY_STEP_MOVED,
    FACTORY_RELAY_STEP_FAILED
} factory_relay_step;

typedef struct factory_relay_flow {
    unsigned char *bytes;
    size_t start;
    size_t end;
    bool finished;
} factory_relay_flow;

typedef struct factory_relay_path {
    factory_relay_flow *flow;
    size_t from_index;
    size_t into_index;
    int64_t (*recv)(void *ctx, int sock_fd, void *buf, size_t cap);
    int64_t (*send)(void *ctx, int sock_fd, const void *buf, size_t len);
} factory_relay_path;

static unsigned char factory_relay_up_buf[FACTORY_RELAY_BUF_BYTES];
static unsigned char factory_relay_down_buf[FACTORY_RELAY_BUF_BYTES];

static bool factory_relay_retry(int64_t result) {
    return result == -(int64_t)EAGAIN || result == -(int64_t)EINTR;
}

static factory_relay_step factory_relay_fill(const factory_relay_world *world, const factory_relay_path *path,
                                             const pnet_pair_wait_t *both) {
    factory_relay_flow *flow = path->flow;
    int64_t got = path->recv(world->ctx, both->sock[path->from_index], flow->bytes, FACTORY_RELAY_BUF_BYTES);
    if (factory_relay_retry(got)) {
        return FACTORY_RELAY_STEP_WAIT;
    }
    if (got < 0 || (size_t)got > FACTORY_RELAY_BUF_BYTES) {
        return FACTORY_RELAY_STEP_FAILED;
    }
    if (got == 0) {
        flow->finished = true;
        (void)world->pair->finish_sending(world->ctx, both->sock[path->into_index]);
        return FACTORY_RELAY_STEP_MOVED;
    }
    flow->start = 0u;
    flow->end = (size_t)got;
    return FACTORY_RELAY_STEP_MOVED;
}

static factory_relay_step factory_relay_empty(const factory_relay_world *world, const factory_relay_path *path,
                                              const pnet_pair_wait_t *both) {
    factory_relay_flow *flow = path->flow;
    size_t left = flow->end - flow->start;
    int64_t put = path->send(world->ctx, both->sock[path->into_index], flow->bytes + flow->start, left);
    if (factory_relay_retry(put) || put == 0) {
        return FACTORY_RELAY_STEP_WAIT;
    }
    if (put < 0 || (size_t)put > left) {
        return FACTORY_RELAY_STEP_FAILED;
    }
    flow->start += (size_t)put;
    return FACTORY_RELAY_STEP_MOVED;
}

static void factory_relay_want(const factory_relay_path *path, pnet_pair_wait_t *both) {
    if (path->flow->finished) {
        return;
    }
    if (path->flow->start < path->flow->end) {
        both->want[path->into_index] |= PNET_POLL_OUT;
    } else {
        both->want[path->from_index] |= PNET_POLL_IN;
    }
}

static factory_relay_step factory_relay_move(const factory_relay_world *world, const factory_relay_path *path,
                                             const pnet_pair_wait_t *both) {
    if (path->flow->finished) {
        return FACTORY_RELAY_STEP_WAIT;
    }
    if (path->flow->start < path->flow->end) {
        bool ready = (both->ready[path->into_index] & PNET_POLL_OUT) != 0u;
        return ready ? factory_relay_empty(world, path, both) : FACTORY_RELAY_STEP_WAIT;
    }
    bool ready = (both->ready[path->from_index] & PNET_POLL_IN) != 0u;
    return ready ? factory_relay_fill(world, path, both) : FACTORY_RELAY_STEP_WAIT;
}

static bool factory_relay_tick(const factory_relay_world *world, const factory_relay_path paths[2],
                               pnet_pair_wait_t *both) {
    factory_relay_want(&paths[0], both);
    factory_relay_want(&paths[1], both);
    int64_t ready = world->pair->wait(world->ctx, both, -1);
    if (ready == -(int64_t)EINTR || ready == 0) {
        return true;
    }
    if (ready < 0) {
        return false;
    }
    if (factory_relay_move(world, &paths[0], both) == FACTORY_RELAY_STEP_FAILED) {
        return false;
    }
    return factory_relay_move(world, &paths[1], both) != FACTORY_RELAY_STEP_FAILED;
}

bool factory_relay_pump(const factory_relay_world *world, int32_t client_fd, int32_t unix_fd) {
    if (world == NULL || world->listen == NULL || world->unix_net == NULL || world->pair == NULL) {
        return false;
    }
    factory_relay_flow upward = {factory_relay_up_buf, 0u, 0u, false};
    factory_relay_flow downward = {factory_relay_down_buf, 0u, 0u, false};
    const factory_relay_path paths[2] = {
        {&upward, 0u, 1u, world->listen->recv, world->unix_net->send},
        {&downward, 1u, 0u, world->unix_net->recv, world->listen->send}
    };
    while (!upward.finished || !downward.finished) {
        pnet_pair_wait_t both = {{client_fd, unix_fd}, {0u, 0u}, {0u, 0u}};
        if (!factory_relay_tick(world, paths, &both)) {
            return false;
        }
    }
    return true;
}
