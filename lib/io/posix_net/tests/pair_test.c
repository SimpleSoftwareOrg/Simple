#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_net/posix_net.h"
#include "lib/io/posix_net/posix_net_pair.h"

enum { PAIR_BLOCK = 65536, PAIR_LIMIT_MS = 3000 };

static char pair_block[PAIR_BLOCK];
static char pair_seen[PAIR_BLOCK];

static bool pair_open(int sock[2]) {
    return socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sock) == 0 &&
           pnet_pair_sys_libc.set_nonblocking(NULL, sock[0]) == 0 &&
           pnet_pair_sys_libc.set_nonblocking(NULL, sock[1]) == 0;
}

static void pair_close(const int sock[2]) {
    (void)close(sock[0]);
    (void)close(sock[1]);
}

static int64_t pair_ask(pnet_pair_wait_t *both, uint32_t first, uint32_t second, int32_t timeout_ms) {
    both->want[0] = first;
    both->want[1] = second;
    return pnet_pair_sys_libc.wait(NULL, both, timeout_ms);
}

static int64_t pair_fill(int sock) {
    int64_t total = 0;
    int64_t put = pnet_sys_libc.send(NULL, sock, pair_block, sizeof pair_block);
    while (put > 0) {
        total += put;
        put = pnet_sys_libc.send(NULL, sock, pair_block, sizeof pair_block);
    }
    return put == -EAGAIN ? total : -1;
}

static int64_t pair_drain(int sock) {
    int64_t total = 0;
    int64_t got = pnet_sys_libc.recv(NULL, sock, pair_seen, sizeof pair_seen);
    while (got > 0) {
        total += got;
        got = pnet_sys_libc.recv(NULL, sock, pair_seen, sizeof pair_seen);
    }
    return got == -EAGAIN ? total : -1;
}

static void pair_set_nonblocking(ctest_t *test) {
    int sock[2];
    CHECK(test, pair_open(sock));
    CHECK_EQ_I64(test, pnet_sys_libc.recv(NULL, sock[0], pair_seen, 1u), -EAGAIN);
    CHECK_EQ_I64(test, pnet_pair_sys_libc.set_nonblocking(NULL, -1), -EBADF);
    pair_close(sock);
}

static void pair_one_way_closed(ctest_t *test, const int sock[2]) {
    char bytes[8] = "";
    CHECK_EQ_I64(test, pnet_sys_libc.send(NULL, sock[0], "last", 4u), 4);
    CHECK_EQ_I64(test, pnet_pair_sys_libc.finish_sending(NULL, sock[0]), 0);
    CHECK_EQ_I64(test, pnet_sys_libc.recv(NULL, sock[1], bytes, sizeof bytes), 4);
    CHECK_EQ_I64(test, pnet_sys_libc.recv(NULL, sock[1], bytes, sizeof bytes), 0);
    CHECK_EQ_I64(test, pnet_sys_libc.send(NULL, sock[0], "more", 4u), -EPIPE);
    CHECK_EQ_I64(test, pnet_sys_libc.send(NULL, sock[1], "back", 4u), 4);
    CHECK_EQ_I64(test, pnet_sys_libc.recv(NULL, sock[0], bytes, sizeof bytes), 4);
    CHECK_EQ_MEM(test, bytes, 4u, "back", 4u);
}

static void pair_half_close(ctest_t *test) {
    int sock[2];
    CHECK(test, pair_open(sock));
    pair_one_way_closed(test, sock);
    pair_close(sock);
    CHECK(test, pair_open(sock));
    const int turned[2] = {sock[1], sock[0]};
    pair_one_way_closed(test, turned);
    pair_close(sock);
    CHECK_EQ_I64(test, pnet_pair_sys_libc.finish_sending(NULL, -1), -EBADF);
}

static void pair_partial_writes(ctest_t *test) {
    int sock[2];
    CHECK(test, pair_open(sock));
    pnet_pair_wait_t both = {{sock[0], sock[1]}, {0u, 0u}, {0u, 0u}};
    int64_t put = pair_fill(sock[0]);
    CHECK(test, put > 0);
    CHECK_EQ_I64(test, pair_ask(&both, PNET_POLL_OUT, 0u, 20), 0);
    CHECK_EQ_U64(test, both.ready[0] | both.ready[1], 0u);
    CHECK_EQ_I64(test, pair_ask(&both, PNET_POLL_OUT, PNET_POLL_IN, PAIR_LIMIT_MS), 1);
    CHECK_EQ_U64(test, both.ready[0], 0u);
    CHECK_EQ_U64(test, both.ready[1], PNET_POLL_IN);
    CHECK_EQ_I64(test, pair_drain(sock[1]), put);
    CHECK_EQ_I64(test, pair_ask(&both, PNET_POLL_OUT, PNET_POLL_IN, PAIR_LIMIT_MS), 1);
    CHECK_EQ_U64(test, both.ready[0], PNET_POLL_OUT);
    CHECK_EQ_U64(test, both.ready[1], 0u);
    pair_close(sock);
}

static void pair_both_events(ctest_t *test) {
    int sock[2];
    CHECK(test, pair_open(sock));
    pnet_pair_wait_t both = {{sock[0], sock[1]}, {0u, 0u}, {0u, 0u}};
    CHECK_EQ_I64(test, pnet_sys_libc.send(NULL, sock[1], "word", 4u), 4);
    CHECK_EQ_I64(test, pair_ask(&both, PNET_POLL_IN | PNET_POLL_OUT, PNET_POLL_IN | PNET_POLL_OUT, PAIR_LIMIT_MS), 2);
    CHECK_EQ_U64(test, both.ready[0], PNET_POLL_IN | PNET_POLL_OUT);
    CHECK_EQ_U64(test, both.ready[1], PNET_POLL_OUT);
    pair_close(sock);
}

static void pair_peer_disappears(ctest_t *test) {
    int sock[2];
    int other[2];
    CHECK(test, pair_open(sock) && pair_open(other));
    pnet_pair_wait_t both = {{sock[0], other[0]}, {0u, 0u}, {0u, 0u}};
    (void)close(sock[1]);
    CHECK_EQ_I64(test, pair_ask(&both, 0u, PNET_POLL_IN, 20), 0);
    CHECK_EQ_I64(test, pair_ask(&both, PNET_POLL_IN, PNET_POLL_IN, PAIR_LIMIT_MS), 1);
    CHECK_EQ_U64(test, both.ready[0], PNET_POLL_IN);
    CHECK_EQ_U64(test, both.ready[1], 0u);
    CHECK_EQ_I64(test, pnet_sys_libc.recv(NULL, sock[0], pair_seen, 1u), 0);
    CHECK_EQ_I64(test, pair_ask(&both, PNET_POLL_OUT, 0u, PAIR_LIMIT_MS), 1);
    CHECK_EQ_U64(test, both.ready[0], PNET_POLL_OUT);
    CHECK_EQ_I64(test, pnet_sys_libc.send(NULL, sock[0], "word", 4u), -EPIPE);
    (void)close(sock[0]);
    pair_close(other);
}

static void pair_hang_up(ctest_t *test) {
    int sock[2];
    int other[2];
    CHECK(test, pair_open(sock) && pair_open(other));
    pnet_pair_wait_t both = {{sock[0], other[0]}, {0u, 0u}, {0u, 0u}};
    CHECK_EQ_I64(test, pnet_pair_sys_libc.finish_sending(NULL, sock[1]), 0);
    CHECK_EQ_I64(test, pair_ask(&both, PNET_PAIR_GONE, PNET_POLL_IN, 20), 0);
    (void)close(sock[1]);
    CHECK_EQ_I64(test, pair_ask(&both, 0u, PNET_POLL_IN, 20), 0);
    CHECK_EQ_I64(test, pair_ask(&both, PNET_PAIR_GONE, PNET_POLL_IN, PAIR_LIMIT_MS), 1);
    CHECK_EQ_U64(test, both.ready[0], PNET_PAIR_GONE);
    CHECK_EQ_U64(test, both.ready[1], 0u);
    (void)close(sock[0]);
    pair_close(other);
}

static void pair_resolve_v4(ctest_t *test) {
    pnet_addr_t found[2];
    size_t count = 0;
    CHECK_EQ_I64(test, pnet_resolve_v4("127.0.0.1", found, 2u, &count), 0);
    CHECK_EQ_U64(test, count, 1u);
    CHECK_EQ_U64(test, found[0].family, PNET_V4);
    CHECK_EQ_U64(test, found[0].ip[0], 127u);
    CHECK(test, pnet_resolve_v4("::1", found, 2u, &count) < 0);
}

static void pair_time_limit(ctest_t *test) {
    int sock[2];
    CHECK(test, pair_open(sock));
    pnet_pair_wait_t both = {{sock[0], sock[1]}, {0u, 0u}, {0u, 0u}};
    uint64_t before = pnet_sys_libc.now_ms(NULL);
    CHECK_EQ_I64(test, pair_ask(&both, PNET_POLL_IN, PNET_POLL_IN, 50), 0);
    uint64_t passed = pnet_sys_libc.now_ms(NULL) - before;
    CHECK(test, passed >= 49u && passed < PAIR_LIMIT_MS);
    CHECK_EQ_I64(test, pair_ask(&both, PNET_POLL_IN, PNET_POLL_IN, 0), 0);
    CHECK_EQ_I64(test, pair_ask(&both, PNET_POLL_OUT, 0u, -1), 1);
    CHECK_EQ_I64(test, pair_ask(&both, PNET_POLL_OUT, 0u, INT32_MIN), 1);
    pair_close(sock);
}

static void pair_misuse(ctest_t *test) {
    int sock[2];
    CHECK(test, pair_open(sock));
    pnet_pair_wait_t both = {{sock[0], 1000000}, {0u, 0u}, {0u, 0u}};
    CHECK_EQ_I64(test, pnet_pair_sys_libc.wait(NULL, NULL, 0), -EINVAL);
    CHECK_EQ_I64(test, pair_ask(&both, 8u, 0u, 0), -EINVAL);
    CHECK_EQ_I64(test, pair_ask(&both, 0u, 8u, 0), -EINVAL);
    CHECK_EQ_I64(test, pair_ask(&both, PNET_POLL_OUT, PNET_POLL_IN, 0), -EBADF);
    pair_close(sock);
}

CTEST_SUITE("posix_net_pair", {"set_nonblocking", pair_set_nonblocking}, {"half_close", pair_half_close},
            {"partial_writes", pair_partial_writes}, {"both_events", pair_both_events},
            {"peer_disappears", pair_peer_disappears}, {"time_limit", pair_time_limit}, {"misuse", pair_misuse},
            {"hang_up", pair_hang_up}, {"resolve_v4", pair_resolve_v4})
