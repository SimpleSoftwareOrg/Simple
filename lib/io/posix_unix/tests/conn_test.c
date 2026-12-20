/* posix_unix: accept, recv, send, wait, wait_some, wait_conn, close over scripted seam. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_unix/posix_unix.h"
#include "lib/io/posix_unix/tests/kit.h"

static void start_listening(ctest_t *t, punix_t *p, punix_slots_t slots) {
    posix_unix_kit_reset();
    CHECK(t, punix_init(p, &posix_unix_k_sys, &uk_token, slots));
    CHECK_EQ_I64(t, punix_listen(p, "/tmp/test.sock", 0600), PUNIX_OK);
    UK.nev = 0;
}

static void t_accept_dynamic_capacity_and_reuse(ctest_t *t) {
    punix_t p;
    int32_t fds[6];
    int wfds[7];
    start_listening(t, &p, (punix_slots_t){fds, wfds, 6});
    uint32_t c = 99;
    for (uint32_t i = 0; i < 6; i++) {
        CHECK_EQ_I64(t, punix_accept(&p, &c), PUNIX_OK);
        CHECK_EQ_U64(t, c, i);
    }
    UK.nev = 0;
    c = 99;
    CHECK_EQ_I64(t, punix_accept(&p, &c), PUNIX_AGAIN);
    CHECK_EQ_U64(t, c, 99);
    UKIT_NOSEQ(t);
    CHECK_EQ_I64(t, punix_close_conn(&p, 2), PUNIX_OK);
    CHECK_EQ_I64(t, punix_accept(&p, &c), PUNIX_OK);
    CHECK_EQ_U64(t, c, 2);
}

static void t_recv_again_eintr_net_eos(ctest_t *t) {
    punix_t p;
    int32_t fds[2];
    int wfds[3];
    start_listening(t, &p, (punix_slots_t){fds, wfds, 2});
    uint32_t c = 0;
    CHECK_EQ_I64(t, punix_accept(&p, &c), PUNIX_OK);
    unsigned char buf[8];
    size_t n = 99;
    punix_buf_t b = {buf, sizeof buf};
    UKIT_SET(recv, -(int64_t)EAGAIN);
    CHECK_EQ_I64(t, punix_recv(&p, c, b, &n), PUNIX_AGAIN);
    CHECK_EQ_U64(t, n, 99);
    UKIT_SET(recv, -(int64_t)EINTR);
    CHECK_EQ_I64(t, punix_recv(&p, c, b, &n), PUNIX_AGAIN);
    UKIT_SET(recv, -(int64_t)ECONNRESET);
    CHECK_EQ_I64(t, punix_recv(&p, c, b, &n), PUNIX_NET);
    UKIT_SET(recv, 0);
    CHECK_EQ_I64(t, punix_recv(&p, c, b, &n), PUNIX_OK);
    CHECK_EQ_U64(t, n, 0);
}

static void t_send_again_eintr_net_short(ctest_t *t) {
    punix_t p;
    int32_t fds[2];
    int wfds[3];
    start_listening(t, &p, (punix_slots_t){fds, wfds, 2});
    uint32_t c = 0;
    CHECK_EQ_I64(t, punix_accept(&p, &c), PUNIX_OK);
    size_t n = 99;
    punix_cbuf_t hi = {"hi", 2};
    UKIT_SET(send, -(int64_t)EAGAIN);
    CHECK_EQ_I64(t, punix_send(&p, c, hi, &n), PUNIX_AGAIN);
    UKIT_SET(send, -(int64_t)EINTR);
    CHECK_EQ_I64(t, punix_send(&p, c, hi, &n), PUNIX_AGAIN);
    UKIT_SET(send, 0);
    CHECK_EQ_I64(t, punix_send(&p, c, hi, &n), PUNIX_AGAIN);
    UKIT_SET(send, -(int64_t)EPIPE);
    CHECK_EQ_I64(t, punix_send(&p, c, hi, &n), PUNIX_NET);
    UKIT_SET(send, 1);
    CHECK_EQ_I64(t, punix_send(&p, c, hi, &n), PUNIX_OK);
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_MEM(t, UK.sent, UK.nsent, "h", 1);
}

static void t_wait_variants(ctest_t *t) {
    punix_t p;
    int32_t fds[3];
    int wfds[4];
    start_listening(t, &p, (punix_slots_t){fds, wfds, 3});
    uint32_t c = 0;
    CHECK_EQ_I64(t, punix_accept(&p, &c), PUNIX_OK);
    CHECK_EQ_I64(t, punix_accept(&p, &c), PUNIX_OK);
    UK.nev = 0;
    CHECK_EQ_I64(t, punix_wait(&p, 25), PUNIX_OK);
    CHECK_EQ_U64(t, UK.wait_n, 3);
    CHECK_EQ_I64(t, UK.wait_fds[0], KU_LFD);
    CHECK_EQ_I64(t, UK.wait_fds[1], 20);
    CHECK_EQ_I64(t, UK.wait_fds[2], 21);

    UKIT_SET(wait, 0);
    CHECK_EQ_I64(t, punix_wait_some(&p, (uint64_t)1u << 1, 10), PUNIX_AGAIN);
    CHECK_EQ_U64(t, UK.wait_n, 1);
    CHECK_EQ_I64(t, UK.wait_fds[0], 21);

    UKIT_SET(wait, -(int64_t)EINTR);
    CHECK_EQ_I64(t, punix_wait_some(&p, 0, 5), PUNIX_AGAIN);
    CHECK_EQ_U64(t, UK.wait_n, 0);
}

static void t_wait_conn_and_close_order(ctest_t *t) {
    punix_t p;
    int32_t fds[3];
    int wfds[4];
    start_listening(t, &p, (punix_slots_t){fds, wfds, 3});
    uint32_t c = 0;
    CHECK_EQ_I64(t, punix_accept(&p, &c), PUNIX_OK);
    CHECK_EQ_I64(t, punix_accept(&p, &c), PUNIX_OK);
    UKIT_SET(waitfd, 1);
    CHECK_EQ_I64(t, punix_wait_conn(&p, 0, PUNIX_WRITABLE, 12), PUNIX_OK);
    CHECK_EQ_I64(t, UK.waitfd_write, 1);
    CHECK_EQ_I64(t, punix_wait_conn(&p, 0, (punix_want_t)99, 12), PUNIX_ARG);

    UK.nev = 0;
    CHECK_EQ_I64(t, punix_close(&p), PUNIX_OK);
    int64_t closed[4];
    CHECK_EQ_U64(t, ukit_closed(closed, 4), 3);
    CHECK_EQ_I64(t, closed[0], 20);
    CHECK_EQ_I64(t, closed[1], 21);
    CHECK_EQ_I64(t, closed[2], KU_LFD);
    CHECK(t, !punix_is_listening(&p));
}

CTEST_SUITE("posix_unix_conn",
    {"accept_dynamic_capacity_and_reuse", t_accept_dynamic_capacity_and_reuse},
    {"recv_again_eintr_net_eos", t_recv_again_eintr_net_eos},
    {"send_again_eintr_net_short", t_send_again_eintr_net_short},
    {"wait_variants", t_wait_variants},
    {"wait_conn_and_close_order", t_wait_conn_and_close_order})
