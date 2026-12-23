#include <errno.h>
#include <string.h>

#include "tools/deskproxy/src/deskproxy_internal.h"

static const core_str_t open_answer = {"HTTP/1.1 200 Connection established\r\n\r\n", 39u};
static const core_str_t refusal = {"HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", 64u};

bool deskproxy_is_test(const deskproxy_options *options, core_str_t name) {
    return options->test_name != NULL && core_str_eq(core_str_from_cstr(options->test_name), name);
}

deskproxy_verdict deskproxy_judge(const deskproxy_work *work, const deskproxy_request *request) {
    if (!deskproxy_name_valid(request->host)) {
        return DESKPROXY_BAD_NAME;
    }
    if (work->hosts.count == 0u) {
        return DESKPROXY_BAD_HOSTS;
    }
    if (!deskproxy_hosts_allow(&work->hosts, request->host)) {
        return DESKPROXY_NOT_LISTED;
    }
    if (request->plain && !deskproxy_is_test(&work->options, request->host)) {
        return DESKPROXY_PLAIN_HTTP;
    }
    uint16_t port = request->plain ? DESKPROXY_PLAIN_PORT : DESKPROXY_TLS_PORT;
    return request->port == port ? DESKPROXY_ALLOWED : DESKPROXY_WRONG_PORT;
}

static void deskproxy_put(deskproxy_flow *flow, const char *bytes, size_t length) {
    memcpy(flow->bytes, bytes, length);
    flow->start = 0u;
    flow->end = length;
}

static void deskproxy_prepare(deskproxy_work *work, const deskproxy_request *request) {
    if (request->plain) {
        deskproxy_put(&work->upward, work->head, work->head_used);
        return;
    }
    deskproxy_put(&work->upward, work->head + work->head_length, work->head_used - work->head_length);
    deskproxy_put(&work->downward, open_answer.ptr, open_answer.len);
}

static bool deskproxy_leave_step(deskproxy_work *work, uint64_t limit, size_t *dropped) {
    const deskproxy_world *world = &work->world;
    uint64_t now = world->net->now_ms(world->ctx);
    if (now >= limit || *dropped >= DESKPROXY_LEAVE_BYTES) {
        return false;
    }
    int64_t ready = world->net->poll(world->ctx, work->guest, PNET_POLL_IN, (int64_t)(limit - now));
    if (ready <= 0) {
        return ready == -EINTR;
    }
    int64_t got = world->net->recv(world->ctx, work->guest, work->head, sizeof work->head);
    if (got <= 0) {
        return got == -EINTR || got == -EAGAIN;
    }
    *dropped += (size_t)got;
    return true;
}

void deskproxy_refuse(deskproxy_work *work) {
    const deskproxy_world *world = &work->world;
    uint64_t limit = world->net->now_ms(world->ctx) + DESKPROXY_LEAVE_MS;
    size_t dropped = 0;
    if (world->net->send(world->ctx, work->guest, refusal.ptr, refusal.len) < 0 ||
        world->pair->finish_sending(world->ctx, work->guest) < 0) {
        return;
    }
    while (deskproxy_leave_step(work, limit, &dropped)) {
    }
}

static void deskproxy_begin(deskproxy_work *work, int32_t guest) {
    work->guest = guest;
    work->outside = -1;
    work->head_used = 0u;
    work->head_length = 0u;
    work->upward.start = 0u;
    work->upward.end = 0u;
    work->upward.finished = false;
    work->downward.start = 0u;
    work->downward.end = 0u;
    work->downward.finished = false;
}

static deskproxy_verdict deskproxy_admit(deskproxy_work *work, deskproxy_request *request) {
    const deskproxy_world *world = &work->world;
    if (world->pair->set_nonblocking(world->ctx, work->guest) < 0) {
        return DESKPROXY_NO_REQUEST;
    }
    deskproxy_verdict verdict = deskproxy_head_receive(work);
    if (verdict != DESKPROXY_ALLOWED) {
        return verdict;
    }
    if (!deskproxy_request_read((core_str_t){work->head, work->head_length}, request)) {
        *request = (deskproxy_request){{NULL, 0u}, 0u, false};
        return DESKPROXY_BAD_REQUEST;
    }
    verdict = deskproxy_judge(work, request);
    return verdict == DESKPROXY_ALLOWED ? deskproxy_open(work, request) : verdict;
}

deskproxy_verdict deskproxy_serve(deskproxy_work *work, int32_t guest) {
    const deskproxy_world *world = &work->world;
    deskproxy_request request = {{NULL, 0u}, 0u, false};
    deskproxy_begin(work, guest);
    deskproxy_verdict verdict = deskproxy_admit(work, &request);
    const deskproxy_record record = {request.host, request.port, verdict};
    work->note.write(work->note.context, &record);
    if (verdict == DESKPROXY_NO_REQUEST) {
        return verdict;
    }
    if (verdict != DESKPROXY_ALLOWED) {
        deskproxy_refuse(work);
        return verdict;
    }
    deskproxy_prepare(work, &request);
    deskproxy_relay(work);
    (void)world->net->close(world->ctx, work->outside);
    return verdict;
}
